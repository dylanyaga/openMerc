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

#include <cstdio>
#include <filesystem>

std::string chunk_text(const MapData &map, int cx, int cy, bool &empty)
{
    static const char *const NAMES[4] = {"sprite", "fsprite", "flags", "zone"};
    std::string layer[4];
    bool zoned = false;

    empty = true;
    for (int l = 0; l < 4; l++) {
        layer[l] = std::string(NAMES[l]) + " = [\n";
    }
    for (int y = 0; y < CHUNK; y++) {
        std::string row[4] = {"  [", "  [", "  [", "  ["};

        for (int x = 0; x < CHUNK; x++) {
            const Tile &t = map.at(cx * CHUNK + x, cy * CHUNK + y);
            const unsigned long long v[4] = {t.sprite, t.fsprite, t.flags, t.zone};

            for (int l = 0; l < 4; l++) {
                row[l] += (x ? ", " : "") + std::to_string(v[l]);
                empty = empty && v[l] == 0;
            }
            zoned = zoned || t.zone != 0;
        }
        for (int l = 0; l < 4; l++) {
            layer[l] += row[l] + "],\n";
        }
    }
    return "# map chunk " + std::to_string(cx) + "," + std::to_string(cy) + ": tiles x " + std::to_string(cx * CHUNK) +
           ".." + std::to_string(cx * CHUNK + CHUNK - 1) + ", y " + std::to_string(cy * CHUNK) + ".." +
           std::to_string(cy * CHUNK + CHUNK - 1) + " (each row x first); flags: the built-in bits 0-31" +
           (zoned ? "; zone: the weather zone" : "") + "\n" + layer[0] + "]\n" + layer[1] + "]\n" + layer[2] + "]\n" +
           (zoned ? layer[3] + "]\n" : "");
}

bool save_chunk(const MapData &map, const std::string &dir, int cx, int cy, std::string &err)
{
    namespace fs = std::filesystem;
    char name[32];
    bool empty;

    snprintf(name, sizeof(name), "%02d-%02d.toml", cx, cy);
    const fs::path path = fs::path(dir) / "map" / name;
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
