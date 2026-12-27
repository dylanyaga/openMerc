/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "edit/content_rename.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

#include "Common/content_read.h"
#include "Common/sprite_ids.h"

namespace fs = std::filesystem;

namespace {

struct Changed {
    fs::path file;
    std::string old_text, text;
};

std::string read_file(const fs::path &file)
{
    std::ifstream f(file, std::ios::binary);
    std::ostringstream s;

    s << f.rdbuf();
    return s.str();
}

/* the files that name the sprite, with the text they get */
std::vector<Changed> files_to_change(const fs::path &content, const std::string &from, const std::string &to)
{
    std::vector<Changed> out;
    std::error_code ec;
    int cx, cy;

    for (const auto &e : fs::recursive_directory_iterator(content, ec)) {
        const fs::path &file = e.path();

        if (file.extension() != ".toml" || parse_chunk_name(file.filename().string(), cx, cy)) {
            continue; /* (the map's have numbers) */
        }
        std::string text = read_file(file), renamed = rename_in_text(text, from, to);

        if (renamed != text) {
            out.push_back({file, std::move(text), std::move(renamed)});
        }
    }
    return out;
}

/* through a file beside it, so a full disk leaves the old one */
bool replace(const fs::path &file, const std::string &text, std::string &err)
{
    const fs::path beside = file.string() + ".tmp";
    std::ofstream f(beside, std::ios::binary);
    std::error_code ec;

    f << text;
    f.close();
    if (f) {
        fs::rename(beside, file, ec);
    }
    if (!f || ec) {
        err = file.string() + ": it cannot be written";
        fs::remove(beside, ec);
        return false;
    }
    return true;
}

} // namespace

bool rename_in_content(const std::string &content, const std::string &from, const std::string &to,
                       const std::function<bool(std::string &err)> &rename, std::string &err)
{
    const std::vector<Changed> files = files_to_change(content, from, to);
    size_t done = 0;

    while (done < files.size() && replace(files[done].file, files[done].text, err)) {
        done++;
    }
    if (done == files.size() && rename(err)) {
        return true;
    }
    std::string worse;

    while (done > 0) {
        done--;
        replace(files[done].file, files[done].old_text, worse);
    }
    return false;
}
