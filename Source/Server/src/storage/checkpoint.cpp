/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * World checkpoints (see checkpoint.h).
 *
 * Layout: <checkpoint_dir>/ckpt-YYYYMMDD-HHMMSSZ-t<tick>/world.db (an
 * online backup of the database) plus MANIFEST ("world.db bytes",
 * "ticker N", "storage sqlite"). Being written: <checkpoint_dir>/.tmp-<name>/.
 * Files replaced by a restore are moved to <checkpoint_dir>/replaced-<time>/
 * (never deleted automatically). Checkpoints from before the database hold
 * the seven .dat files instead: restore refuses those.
 */
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>

#include "sqlite3.h"

#include "storage/db/db_schema.h"
#include "core/server.h"
#include "storage/checkpoint.h"
#include "app/app.h"
#include "core/world.h"
#include "app/game_log.h"

namespace {

bool write_all(int fd, const char *p, size_t n)
{
    while (n) {
        ssize_t w = write(fd, p, n);

        if (w < 0 && errno == EINTR) {
            continue;
        }
        if (w <= 0) {
            return false;
        }
        p += w;
        n -= (size_t)w;
    }
    return true;
}

bool write_file(const std::string &path, const char *p, size_t n)
{
    int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    bool ok;

    if (fd == -1) {
        return false;
    }
    ok = write_all(fd, p, n) && fsync(fd) == 0;
    return close(fd) == 0 && ok;
}

/* making what is written at a path durable: open it (O_RDONLY for a file's
   contents, with O_DIRECTORY for a directory's entries: a rename or a new
   file in it) and fsync it */
bool sync_path(const std::string &path, int open_flags)
{
    int fd = open(path.c_str(), open_flags);
    bool ok;

    if (fd == -1) {
        return false;
    }
    ok = fsync(fd) == 0;
    close(fd);
    return ok;
}

bool fsync_dir(const std::string &path)
{
    return sync_path(path, O_RDONLY | O_DIRECTORY);
}

void remove_tree(const std::string &path)
{
    DIR *d = opendir(path.c_str());
    struct dirent *e;

    if (d) {
        while ((e = readdir(d))) {
            if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) {
                unlink((path + "/" + e->d_name).c_str());
            }
        }
        closedir(d);
    }
    rmdir(path.c_str());
}

/* complete checkpoints, oldest first */
std::vector<std::string> list_checkpoints(const std::string &dir)
{
    std::vector<std::string> out;
    DIR *d = opendir(dir.c_str());
    struct dirent *e;

    if (!d) {
        return out;
    }
    while ((e = readdir(d))) {
        if (strncmp(e->d_name, "ckpt-", 5) == 0) {
            out.push_back(e->d_name);
        }
    }
    closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}

std::string stamp(time_t t)
{
    char buf[32];
    struct tm tm;

    gmtime_r(&t, &tm);
    strftime(buf, sizeof(buf), "%Y%m%d-%H%M%SZ", &tm);
    return buf;
}

const char *const DB_PART = "world.db";

/* does checkpoint directory <path> hold a database (not old .dat files)? */
bool is_db_checkpoint(const std::string &path)
{
    struct stat st;

    return stat((path + "/" + DB_PART).c_str(), &st) == 0;
}

/* SQLite's online backup of <src> into <dest>, in one step: one read
   transaction, so the copy is the last committed snapshot, while the
   snapshot writer goes on committing (WAL) */
bool backup_db(const std::string &src, const std::string &dest, std::string &err)
{
    sqlite3 *from = nullptr, *to = nullptr;
    sqlite3_backup *b;
    bool ok = false;

    if (sqlite3_open_v2(src.c_str(), &from, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK ||
        sqlite3_open_v2(dest.c_str(), &to, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) {
        err = from ? sqlite3_errmsg(to ? to : from) : "out of memory";
    } else if ((b = sqlite3_backup_init(to, "main", from, "main")) == nullptr) {
        err = sqlite3_errmsg(to);
    } else {
        int rc = sqlite3_backup_step(b, -1);

        sqlite3_backup_finish(b);
        ok = rc == SQLITE_DONE;
        if (!ok) {
            err = sqlite3_errstr(rc);
        }
    }
    /* one self-contained file: no -wal next to it */
    if (ok && sqlite3_exec(to, "PRAGMA journal_mode=DELETE", nullptr, nullptr, nullptr) != SQLITE_OK) {
        err = sqlite3_errmsg(to);
        ok = false;
    }
    sqlite3_close_v2(to);
    sqlite3_close_v2(from);
    return ok;
}

bool fsync_file(const std::string &path)
{
    return sync_path(path, O_RDONLY);
}

/* restore: a database checkpoint back as the live database; the live one
   (with its -wal and -shm) is moved aside */
int restore_db(const std::string &dir, const std::string &src, const std::string &name, time_t now, char *moved_to,
               int movedsize)
{
    std::string from = src + "/" + DB_PART, live = db_file(), tmp = live + ".restore", moved, err;
    sqlite3 *db = nullptr;
    bool ok = false;

    /* check it first: an intact database */
    if (sqlite3_open_v2(from.c_str(), &db, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK) {
        sqlite3_stmt *st = nullptr;

        if (sqlite3_prepare_v2(db, "PRAGMA quick_check", -1, &st, nullptr) == SQLITE_OK &&
            sqlite3_step(st) == SQLITE_ROW) {
            ok = strcmp((const char *)sqlite3_column_text(st, 0), "ok") == 0;
        }
        sqlite3_finalize(st);
    }
    sqlite3_close_v2(db);
    if (!ok) {
        fprintf(stderr, "merc-server: checkpoint %s: the database is damaged\n", name.c_str());
        return 1;
    }
    if (!backup_db(from, tmp, err) || !fsync_file(tmp)) {
        fprintf(stderr, "merc-server: cannot copy %s: %s\n", from.c_str(), err.c_str());
        unlink(tmp.c_str());
        return 1;
    }
    moved = dir + "/replaced-" + stamp(now);
    if (mkdir(moved.c_str(), 0700)) {
        perror(moved.c_str());
        unlink(tmp.c_str());
        return 1;
    }
    std::vector<std::pair<std::string, std::string>> done; /* where each file was and is */
    std::string failed;

    for (const char *suffix : {"", "-wal", "-shm"}) {
        const std::string f = live + suffix, aside = moved + "/" + f.substr(f.find_last_of('/') + 1);

        if (rename(f.c_str(), aside.c_str()) == 0) {
            done.emplace_back(f, aside);
        } else if (errno != ENOENT) {
            failed = f;
            break;
        }
    }
    if (failed.empty() && rename(tmp.c_str(), live.c_str())) {
        failed = live;
    }
    if (!failed.empty()) {
        perror(failed.c_str());
        unlink(tmp.c_str());
        bool back = true;
        for (const auto &[was, aside] : done) {
            back = rename(aside.c_str(), was.c_str()) == 0 && back;
        }
        if (back) {
            rmdir(moved.c_str());
            fprintf(stderr, "merc-server: nothing was restored; the world is as it was\n");
        } else {
            fprintf(stderr, "merc-server: nothing was restored; the world is in %s: move its files back\n",
                    moved.c_str());
        }
        return 1;
    }
    fsync_dir(".");
    printf("Restored %s (the database). The files it replaced are in %s.\n", name.c_str(), moved.c_str());
    if (moved_to) {
        snprintf(moved_to, movedsize, "%s", moved.c_str());
    }
    return 0;
}

} // namespace

/* background part of a database checkpoint */
void Checkpointer::write(std::string db, std::string name, int ticker, std::chrono::steady_clock::time_point began)
{
    std::string tmp = dir + "/.tmp-" + name, final_dir = dir + "/" + name, err, manifest;
    struct stat st;
    bool ok;

    remove_tree(tmp);
    ok = mkdir(tmp.c_str(), 0700) == 0 && backup_db(db, tmp + "/" + DB_PART, err) && fsync_file(tmp + "/" + DB_PART) &&
         stat((tmp + "/" + DB_PART).c_str(), &st) == 0;
    if (ok) {
        manifest = std::string(DB_PART) + " " + std::to_string((long long)st.st_size) + "\nticker " +
                   std::to_string(ticker) + "\nstorage sqlite\n";
        ok = write_file(tmp + "/MANIFEST", manifest.data(), manifest.size()) && fsync_dir(tmp) &&
             rename(tmp.c_str(), final_dir.c_str()) == 0 && fsync_dir(dir);
    }
    if (!ok) {
        xlog("Checkpoint %s FAILED: %s", name.c_str(), err.empty() ? strerror(errno) : err.c_str());
        remove_tree(tmp);
    } else {
        std::vector<std::string> all = list_checkpoints(dir);
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();

        for (size_t n = 0; keep > 0 && all.size() > (size_t)keep && n < all.size() - (size_t)keep; n++) {
            remove_tree(dir + "/" + all[n]);
        }
        xlog("Checkpoint %s written (database backup, tick %d, %.1f MB, %.1f s)", name.c_str(), ticker,
             st.st_size / 1048576.0, secs);
    }
    writing = false;
}

/* start a backup of the database (the last committed snapshot) */
bool Checkpointer::take(void)
{
    auto began = std::chrono::steady_clock::now();
    time_t now = time(NULL);

    if (writing) {
        return false;
    }
    if (writer.joinable()) {
        writer.join();
    }
    int ticker = globals()->ticker; /* packed field: copy before passing it on */

    mkdir(dir.c_str(), 0700);
    writing = true;
    writer = std::thread(&Checkpointer::write, this, std::string(db_file()),
                         "ckpt-" + stamp(now) + "-t" + std::to_string(ticker), ticker, began);
    next_due = now + minutes * 60;
    return true;
}

void Checkpointer::configure(void)
{
    int old = minutes;

    if (writing) {
        finish(); /* the writer reads dir and keep */
    }
    dir = app().config.get("checkpoint_dir", ".checkpoint");
    minutes = app().config.get_int("checkpoint_minutes", 15);
    keep = app().config.get_int("checkpoint_keep", 4);
    if (keep < 1) {
        keep = 1;
    }
    if (minutes != old && minutes > 0) {
        next_due = time(NULL) + minutes * 60;
    }
}

void Checkpointer::start(bool first)
{
    configure();
    if (minutes <= 0) {
        xlog("Checkpoints are off (checkpoint_minutes = 0)");
        return;
    }
    xlog("Checkpoints every %d minute(s) in %s, keeping %d", minutes, dir.c_str(), keep);
    if (first) {
        take(); /* the clean start: a restore never goes back past it */
    } else {
        next_due = time(NULL) + minutes * 60;
    }
}

void Checkpointer::poll(void)
{
    if (minutes > 0 && time(NULL) >= next_due) {
        take();
    }
}

bool Checkpointer::now(void)
{
    return take();
}

void Checkpointer::finish(void)
{
    if (writer.joinable()) {
        writer.join();
    }
}

bool Checkpointer::newest(char *name, int namesize, long *age) const
{
    std::vector<std::string> all;
    struct stat st;
    /* server.conf's, not the serving one's (status runs in its own process) */
    std::string where = app().config.get("checkpoint_dir", ".checkpoint");

    all = list_checkpoints(where);
    if (all.empty() || stat((where + "/" + all.back()).c_str(), &st)) {
        return false;
    }
    snprintf(name, namesize, "%s", all.back().c_str());
    *age = (long)(time(NULL) - st.st_mtime);
    return true;
}

/* merc-server restore [list|<name>] */
int cmd_restore(const char *which, char *moved_to, int movedsize)
{
    std::vector<std::string> all;
    std::string name, src, dir;
    time_t now = time(NULL);

    app().config.load_quiet();
    dir = app().config.get("checkpoint_dir", ".checkpoint");
    all = list_checkpoints(dir);

    if (which && strcmp(which, "list") == 0) {
        if (all.empty()) {
            printf("No checkpoints in %s.\n", dir.c_str());
        }
        for (const std::string &c : all) {
            struct stat st;

            if (stat((dir + "/" + c).c_str(), &st) == 0) {
                printf("%s  (%ld min ago%s)\n", c.c_str(), (long)(now - st.st_mtime) / 60,
                       is_db_checkpoint(dir + "/" + c) ? "" : ", old .dat files: cannot be restored");
            }
        }
        return 0;
    }
    if (all.empty()) {
        fprintf(stderr, "merc-server: no checkpoints in %s\n", dir.c_str());
        return 1;
    }
    if (which) {
        name = which;
    } else {
        /* the newest database checkpoint */
        for (auto it = all.rbegin(); it != all.rend() && name.empty(); ++it) {
            if (is_db_checkpoint(dir + "/" + *it)) {
                name = *it;
            }
        }
        if (name.empty()) {
            fprintf(stderr, "merc-server: no checkpoint of the database in %s\n", dir.c_str());
            return 1;
        }
    }
    if (std::find(all.begin(), all.end(), name) == all.end()) {
        fprintf(stderr, "merc-server: no checkpoint %s (see: merc-server restore list)\n", name.c_str());
        return 1;
    }
    src = dir + "/" + name;
    if (!is_db_checkpoint(src)) {
        fprintf(stderr, "merc-server: %s holds .dat files from before the database; they cannot be restored\n",
                name.c_str());
        return 1;
    }
    return restore_db(dir, src, name, now, moved_to, movedsize);
}
