/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "edit/save_plan.h"
#include "world/words.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace {

const char *const BACKUP_DIR = ".studio-backup";

struct Done {
    fs::path path, backup;
    bool existed;
};

fs::path backups_root(const fs::path &content)
{
    return content / BACKUP_DIR;
}

std::vector<fs::path> backup_dirs(const fs::path &content) /* oldest first */
{
    std::vector<fs::path> out;
    std::error_code ec;

    for (const auto &e : fs::directory_iterator(backups_root(content), ec)) {
        if (e.is_directory(ec)) {
            out.push_back(e.path());
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool write_file(const fs::path &path, const std::string &text)
{
    std::ofstream f(path, std::ios::binary);

    f << text;
    f.flush();
    return (bool)f;
}

std::string read_file(const fs::path &path)
{
    std::ifstream f(path, std::ios::binary);
    std::ostringstream s;

    s << f.rdbuf();
    return s.str();
}

std::string stamp()
{
    const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    char buf[32];

    std::strftime(buf, sizeof(buf), "%Y%m%d-%H%M%S", std::localtime(&t));
    return buf;
}

void put_back(const std::vector<Done> &done)
{
    std::error_code ec;

    for (auto it = done.rbegin(); it != done.rend(); ++it) {
        if (it->existed) {
            fs::copy_file(it->backup, it->path, fs::copy_options::overwrite_existing, ec);
        } else {
            fs::remove(it->path, ec);
        }
    }
}

} // namespace

int backup_count(const fs::path &content)
{
    return (int)backup_dirs(content).size();
}

bool apply_file_ops(const fs::path &content, const std::vector<FileOp> &ops, std::string &err)
{
    std::error_code ec;
    std::set<fs::path> written;
    std::vector<const FileOp *> todo;

    for (const FileOp &op : ops) {
        if (!op.remove) {
            written.insert(op.path);
        }
    }
    for (const FileOp &op : ops) {
        if (op.remove && (written.count(op.path) || !fs::exists(op.path, ec))) {
            continue;
        }
        todo.push_back(&op);
    }
    if (todo.empty()) {
        return true;
    }

    /* 1. the backup: a failure here changes nothing */
    fs::path dir = backups_root(content) / stamp();

    for (int n = 2; fs::exists(dir, ec); n++) {
        dir = backups_root(content) / (stamp() + "-" + std::to_string(n));
    }
    fs::create_directories(dir, ec);
    if (ec) {
        err = dir.string() + ": cannot make the backup folder: " + ec.message();
        return false;
    }
    write_file(backups_root(content) / ".gitignore", "*\n");

    std::vector<Done> done;
    std::string manifest;

    for (const FileOp *op : todo) {
        const fs::path rel = fs::relative(op->path, content, ec);
        const bool existed = fs::exists(op->path, ec);
        fs::path copy;

        if (ec || rel.empty() || *rel.begin() == "..") {
            err = op->path.string() + ": outside the content folder";
            fs::remove_all(dir, ec);
            return false;
        }
        if (existed) {
            copy = dir / rel;
            fs::create_directories(copy.parent_path(), ec);
            fs::copy_file(op->path, copy, ec);
            if (ec) {
                err = op->path.string() + ": cannot back up: " + ec.message();
                fs::remove_all(dir, ec);
                return false;
            }
        }
        manifest += std::string(existed ? (op->remove ? "D " : "M ") : "C ") + rel.generic_string() + "\n";
        done.push_back({op->path, copy, existed});
    }
    if (!write_file(dir / "manifest.txt", manifest)) {
        err = dir.string() + ": cannot write the backup list";
        fs::remove_all(dir, ec);
        return false;
    }

    /* 2. every new text goes to a temporary file first */
    std::vector<fs::path> temps;
    auto drop_temps = [&]() {
        for (const fs::path &t : temps) {
            fs::remove(t, ec);
        }
    };

    for (const FileOp *op : todo) {
        if (op->remove) {
            continue;
        }
        const fs::path tmp = op->path.string() + ".tmp";

        fs::create_directories(op->path.parent_path(), ec);
        temps.push_back(tmp);
        if (!write_file(tmp, op->text)) {
            err = tmp.string() + ": write failed (disk full or no permission?); nothing was changed";
            drop_temps();
            fs::remove_all(dir, ec);
            return false;
        }
    }

    /* 3. the swap; if one step fails, the steps before it are undone from the backup */
    std::vector<Done> changed;

    for (size_t i = 0; i < todo.size(); i++) {
        const FileOp *op = todo[i];

        if (op->remove) {
            fs::remove(op->path, ec);
        } else {
            fs::rename(op->path.string() + ".tmp", op->path, ec);
        }
        if (ec) {
            err = op->path.string() + ": " + ec.message();
            changed.push_back(done[i]); /* it may be half done */
            put_back(changed);
            drop_temps();
            fs::remove_all(dir, ec);
            return false;
        }
        changed.push_back(done[i]);
    }

    /* 4. old backups go */
    std::vector<fs::path> all = backup_dirs(content);

    for (size_t i = 0; all.size() - i > (size_t)BACKUPS_KEPT; i++) {
        fs::remove_all(all[i], ec);
    }
    return true;
}

bool restore_last_backup(const fs::path &content,
                         const std::function<bool(const std::string &file, std::string &err)> &fits, std::string &what,
                         std::string &err)
{
    const std::vector<fs::path> all = backup_dirs(content);
    std::error_code ec;

    if (all.empty()) {
        err = "there is no backup yet";
        return false;
    }
    const fs::path dir = all.back();

    for (const auto &e : fs::recursive_directory_iterator(dir, ec)) {
        if (e.path().extension() == ".toml" && !fits(e.path().string(), err)) {
            return false;
        }
    }
    std::istringstream list(read_file(dir / "manifest.txt"));
    std::string line;
    int n = 0;

    while (std::getline(list, line)) {
        if (line.size() < 3 || line[1] != ' ') {
            continue;
        }
        const fs::path rel = line.substr(2);
        const fs::path target = content / rel;

        if (rel.empty() || *rel.begin() == ".." || rel.is_absolute()) {
            continue;
        }
        if (line[0] == 'C') {
            fs::remove(target, ec);
        } else {
            fs::create_directories(target.parent_path(), ec);
            fs::copy_file(dir / rel, target, fs::copy_options::overwrite_existing, ec);
            if (ec) {
                err = target.string() + ": " + ec.message();
                return false; /* the backup stays, so it can be tried again */
            }
        }
        n++;
    }
    fs::remove_all(dir, ec);
    what = "Restored " + counted((size_t)n, "file") + " from backup " + dir.filename().string();
    return true;
}
