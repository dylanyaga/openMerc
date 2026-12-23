/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/content_check.h"

#include <filesystem>
#include <cstdlib>
#include <fstream>

namespace fs = std::filesystem;

ContentCheck check_content_folder(const std::string &dir)
{
    ContentCheck out;
    std::error_code ec;
    const fs::path root(dir);

    if (!fs::is_directory(root, ec)) {
        out.errors.push_back(dir + ": not a folder");
        return out;
    }
    const std::string hint = " (is this the server's content folder? --content DIR)";

    if (!fs::is_directory(root / "map", ec)) {
        out.errors.push_back((root / "map").string() + ": no such folder" + hint);
        return out;
    }
    int chunks = 0;

    for (const auto &e : fs::directory_iterator(root / "map", ec)) {
        chunks += e.path().extension() == ".toml";
    }
    if (chunks == 0) {
        out.errors.push_back((root / "map").string() + ": holds no chunk files (CC-RR.toml)" + hint);
    }
    for (const char *sub : {"items", "item_templates", "char_templates", "npcs"}) {
        if (!fs::is_directory(root / sub, ec)) {
            out.warnings.push_back(std::string(sub) +
                                   "/ is missing: a save would make it; the server's content has one");
        }
    }
    const fs::path probe = root / ".studio-write-test";

    {
        std::ofstream f(probe);

        f << "x";
        if (!f) {
            out.warnings.push_back(dir + ": cannot be written, saving will fail");
        }
    }
    fs::remove(probe, ec);
    return out;
}

std::vector<int> running_servers()
{
    std::vector<int> out;
    std::error_code ec;

    if (!fs::is_directory("/proc", ec)) {
        return out;
    }
    for (const auto &e : fs::directory_iterator("/proc", ec)) {
        const std::string name = e.path().filename().string();
        int pid = 0;

        if (name.empty() || name.find_first_not_of("0123456789") != std::string::npos) {
            continue;
        }
        pid = std::atoi(name.c_str());
        std::ifstream comm(e.path() / "comm");
        std::string text;

        std::getline(comm, text);
        if (text == "merc-server") {
            out.push_back(pid);
        }
    }
    return out;
}

std::string server_warning(const std::vector<int> &pids)
{
    if (pids.empty()) {
        return "";
    }
    return "a game server is running (pid " + std::to_string(pids[0]) + (pids.size() > 1 ? " and others" : "") +
           "): it does not see these changes until you stop it and run merc-server load-content";
}
