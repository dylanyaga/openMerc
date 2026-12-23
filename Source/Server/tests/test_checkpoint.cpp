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
 * Checkpoints and restore (checkpoint.cpp).
 */
#include "testutil.h"

#include <algorithm>
#include <cstring>
#include <unistd.h>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "core/server.h"
#include "storage/checkpoint.h"
#include "app/app.h"
#include "core/world.h"

static std::vector<fs::path> checkpoints(void)
{
    std::vector<fs::path> out;

    if (fs::exists(".checkpoint")) {
        for (const auto &e : fs::directory_iterator(".checkpoint")) {
            if (e.path().filename().string().rfind("ckpt-", 0) == 0) {
                out.push_back(e.path());
            }
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

static void take(void)
{
    REQUIRE(app().checkpoints.now());
    app().checkpoints.finish();
    usleep(1100000); /* checkpoint names have one-second times (plus the tick) */
}

namespace {

int db_count(const char *path, const char *sql)
{
    Db db;

    REQUIRE(db.open(path, false));
    Stmt st(db, sql);
    REQUIRE(st.step());
    return st.integer(0);
}

} // namespace

TEST_CASE("checkpoint: a backup of world.db, written atomically, the oldest pruned")
{
    OpenWorld w;
    int chars = db_count("world.db", "SELECT count(*) FROM characters");

    write_file("server.conf", "checkpoint_keep = 2\n");
    app().config.load_quiet();
    app().checkpoints.configure();
    take();

    auto all = checkpoints();
    REQUIRE(all.size() == 1);
    CHECK(fs::exists(all[0] / "world.db"));
    CHECK_FALSE(fs::exists(all[0] / "world.db-wal")); /* one self-contained file */
    CHECK(read_file(all[0] / "MANIFEST").find("ticker") != std::string::npos);
    CHECK(db_count((all[0] / "world.db").c_str(), "SELECT count(*) FROM characters") == chars);
    for (const auto &e : fs::directory_iterator(".checkpoint")) {
        CHECK(e.path().filename().string().rfind(".tmp-", 0) != 0); /* nothing half-written left */
    }

    take();
    take();
    CHECK(checkpoints().size() == 2);
    CHECK(checkpoints().back().string() > all[0].string());
}

TEST_CASE("restore: the newest checkpoint back as world.db, the live one moved aside")
{
    OpenWorld w;
    std::string out, newest;
    char name[128];
    long age;
    int chars = db_count("world.db", "SELECT count(*) FROM characters");

    app().config.load_quiet();
    app().checkpoints.configure();
    take();
    REQUIRE(app().checkpoints.newest(name, sizeof(name), &age));
    CHECK(age < 5);
    newest = name;

    /* the world goes on (a character disappears), then is restored */
    {
        Db db;
        REQUIRE(db.open("world.db", false));
        REQUIRE(db.exec("DELETE FROM characters WHERE id=1"));
    }
    out = capture_stdout([] { CHECK(cmd_restore("list") == 0); });
    CHECK(out.find(newest) != std::string::npos);
    char moved[256] = "";
    out = capture_stdout([&] { CHECK(cmd_restore(nullptr, moved, sizeof(moved)) == 0); });
    CHECK(out.find("Restored " + newest + " (the database)") != std::string::npos);
    CHECK(std::string(moved).rfind(".checkpoint/replaced-", 0) == 0);
    CHECK(db_count("world.db", "SELECT count(*) FROM characters") == chars);
    CHECK(db_count((fs::path(moved) / "world.db").c_str(), "SELECT count(*) FROM characters") == chars - 1);
}

TEST_CASE("restore: when the files cannot be swapped, the world stays as it was")
{
    if (geteuid() == 0) {
        MESSAGE("root may move everything: skipped");
        return;
    }
    OpenWorld w;
    std::string err;

    app().config.load_quiet();
    app().checkpoints.configure();
    take();
    const std::string live = read_file("world.db");
    /* a folder without write permission cannot be moved into another one */
    fs::remove("world.db-shm");
    fs::create_directory("world.db-shm");
    fs::permissions("world.db-shm", fs::perms::owner_read | fs::perms::owner_exec);
    err = capture_stderr([] { CHECK(cmd_restore(nullptr) == 1); });
    CHECK(err.find("the world is as it was") != std::string::npos);
    CHECK(read_file("world.db") == live);
    CHECK_FALSE(fs::exists("world.db.restore"));
    for (const auto &e : fs::directory_iterator(".checkpoint")) {
        CHECK(e.path().filename().string().rfind("replaced-", 0) != 0);
    }
    fs::permissions("world.db-shm", fs::perms::owner_all);
}

TEST_CASE("restore: refuses unknown and damaged checkpoints; old .dat ones cannot be restored")
{
    OpenWorld w;
    std::string err, out;

    err = capture_stderr([] { CHECK(cmd_restore(nullptr) == 1); }); /* none yet */
    CHECK(err.find("no checkpoints") != std::string::npos);

    /* one from before the database: the seven .dat files */
    fs::create_directories(".checkpoint/ckpt-20200101-000000Z-t1");
    write_file(".checkpoint/ckpt-20200101-000000Z-t1/char.dat", "old");
    err = capture_stderr([] { CHECK(cmd_restore(nullptr) == 1); });
    CHECK(err.find("no checkpoint of the database") != std::string::npos);
    err = capture_stderr([] { CHECK(cmd_restore("ckpt-20200101-000000Z-t1") == 1); });
    CHECK(err.find("cannot be restored") != std::string::npos);
    out = capture_stdout([] { CHECK(cmd_restore("list") == 0); });
    CHECK(out.find("old .dat files") != std::string::npos);

    app().config.load_quiet();
    app().checkpoints.configure();
    take();
    err = capture_stderr([] { CHECK(cmd_restore("ckpt-nosuch") == 1); });
    CHECK(err.find("no checkpoint ckpt-nosuch") != std::string::npos);

    auto all = checkpoints();
    REQUIRE(all.size() == 2);
    std::string live = read_file("world.db");
    write_file(all[1] / "world.db", "not a database at all");
    err = capture_stderr([] { CHECK(cmd_restore(nullptr) == 1); });
    CHECK(err.find("damaged") != std::string::npos);
    CHECK(read_file("world.db") == live); /* untouched */
}

static bool has(const std::string &s, const std::string &part)
{
    return s.find(part) != std::string::npos;
}

static std::vector<fs::path> checkpoints_in(const char *dir)
{
    std::vector<fs::path> out;

    if (fs::exists(dir)) {
        for (const auto &e : fs::directory_iterator(dir)) {
            if (e.path().filename().string().rfind("ckpt-", 0) == 0) {
                out.push_back(e.path());
            }
        }
    }
    return out;
}

TEST_CASE("checkpoint: the settings, the start-up lines, when poll takes one, the manifest")
{
    OpenWorld w;
    char name[128];
    long age;
    std::string out;

    /* off: no lines but this one, none taken, even when polled */
    write_file("server.conf", "checkpoint_minutes = 0\ncheckpoint_dir = cps\n");
    app().config.load_quiet();
    out = logged([] {
        app().checkpoints.start();
        app().checkpoints.poll();
        app().checkpoints.finish();
    });
    CHECK(has(out, "Checkpoints are off (checkpoint_minutes = 0)"));
    CHECK(checkpoints_in("cps").empty());
    CHECK_FALSE(app().checkpoints.newest(name, sizeof(name), &age));

    /* on, not first: the line, none taken, and poll waits for the interval */
    write_file("server.conf", "checkpoint_minutes = 1\ncheckpoint_keep = 0\ncheckpoint_dir = cps\n");
    app().config.load_quiet();
    out = logged([] {
        app().checkpoints.start(false);
        app().checkpoints.poll();
        app().checkpoints.finish();
    });
    CHECK(has(out, "Checkpoints every 1 minute(s) in cps, keeping 1")); /* keep < 1 is 1 */
    CHECK(checkpoints_in("cps").empty());

    /* first: one taken at once, logged when written; poll then waits */
    out = logged([] {
        app().checkpoints.start(true);
        app().checkpoints.finish();
        app().checkpoints.poll();
        app().checkpoints.finish();
    });
    auto all = checkpoints_in("cps");
    REQUIRE(all.size() == 1);
    int ticker = world.globals->ticker;
    std::string ckpt = all[0].filename().string();
    CHECK(ckpt.size() == std::string("ckpt-20261127-120000Z-t").size() + std::to_string(ticker).size());
    CHECK(ckpt.substr(ckpt.size() - std::to_string(ticker).size() - 2) == "-t" + std::to_string(ticker));
    CHECK(has(out, "Checkpoint " + ckpt + " written (database backup, tick " + std::to_string(ticker) + ", "));
    CHECK(read_file(all[0] / "MANIFEST") == "world.db " + std::to_string(fs::file_size(all[0] / "world.db")) +
                                                    "\nticker " + std::to_string(ticker) + "\nstorage sqlite\n");
    REQUIRE(app().checkpoints.newest(name, sizeof(name), &age));
    CHECK(std::string(name) == ckpt);

    /* the same interval again: next_due stays; a new interval: due a minute on */
    app().checkpoints.configure();
    app().checkpoints.poll();
    app().checkpoints.finish();
    CHECK(checkpoints_in("cps").size() == 1);

    fs::remove("server.conf");
    app().config.load_quiet();
    app().checkpoints.configure();
}

TEST_CASE("checkpoint: destroying the Checkpointer waits for a checkpoint being written")
{
    OpenWorld w;

    write_file("server.conf", "checkpoint_dir = gone\n");
    app().config.load_quiet();
    {
        Checkpointer c;

        c.configure();
        REQUIRE(c.now());
    } /* a joinable thread destroyed would be std::terminate */
    auto all = checkpoints_in("gone");
    REQUIRE(all.size() == 1);
    CHECK(fs::exists(all[0] / "MANIFEST"));
    for (const auto &e : fs::directory_iterator("gone")) {
        CHECK(e.path().filename().string().rfind(".tmp-", 0) != 0);
    }
    fs::remove("server.conf");
    app().config.load_quiet();
}
