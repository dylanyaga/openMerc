/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/chunk_writer.h"

#include "Common/content_text.h"

#include <cstdio>
#include <filesystem>

std::string chunk_text(const MapData &map, int cx, int cy, bool &empty)
{
    return chunk_toml(
            cx, cy,
            [&](int x, int y) {
                const Tile &t = map.at(cx * CHUNK + x, cy * CHUNK + y);

                return ChunkTile{t.sprite, t.fsprite, t.flags, t.zone};
            },
            empty);
}

bool save_chunk(const MapData &map, const std::string &dir, int cx, int cy, std::string &err)
{
    namespace fs = std::filesystem;
    bool empty;
    const fs::path path = fs::path(dir) / "map" / chunk_file_name(cx, cy);
    const std::string text = chunk_text(map, cx, cy, empty);
    std::error_code ec;

    if (empty) {
        fs::remove(path, ec);
        return true;
    }
    fs::create_directories(path.parent_path(), ec);
    const fs::path tmp = path.string() + ".tmp";
    FILE *f = fopen(tmp.c_str(), "w");

    if (!f) {
        err = tmp.string() + ": cannot write";
        return false;
    }
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();

    if (fclose(f) != 0 || !ok) {
        err = tmp.string() + ": write failed";
        fs::remove(tmp, ec);
        return false;
    }
    fs::rename(tmp, path, ec);
    if (ec) {
        err = path.string() + ": " + ec.message();
        return false;
    }
    return true;
}
