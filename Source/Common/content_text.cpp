/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/content_text.h"

#include <cctype>
#include <cstdio>
#include "Common/quote.h"

namespace {

std::string quote(const std::string &s)
{
    return toml_quote((const unsigned char *)s.data(), s.size());
}

std::string element_text(const TomlValue &v)
{
    switch (v.type) {
    case TomlValue::Type::integer:
        return std::to_string(v.integer);
    case TomlValue::Type::string:
        return quote(v.string);
    case TomlValue::Type::array: {
        std::string s = "[";

        for (size_t i = 0; i < v.array.size(); i++) {
            s += (i ? ", " : "") + element_text(v.array[i]);
        }
        return s + "]";
    }
    }
    return "";
}

std::string value_text(const TomlValue &v)
{
    if (v.type != TomlValue::Type::array || v.array.empty() || v.array[0].type == TomlValue::Type::integer) {
        return element_text(v);
    }
    std::string s = "[\n"; /* rows of an array of arrays or strings: one a line */

    for (const TomlValue &e : v.array) {
        s += "  " + element_text(e) + ",\n";
    }
    return s + "]";
}

} // namespace

bool toml_zero(const TomlValue &v)
{
    switch (v.type) {
    case TomlValue::Type::integer:
        return v.integer == 0;
    case TomlValue::Type::string:
        return v.string.empty();
    case TomlValue::Type::array:
        for (const TomlValue &e : v.array) {
            if (!toml_zero(e)) {
                return false;
            }
        }
        return true;
    }
    return true;
}

std::string record_toml(const std::string &comment, const TomlTable &table)
{
    std::string out = comment.empty() ? "" : comment + "\n";
    char key[64];

    for (const auto &kv : table) {
        if (toml_zero(kv.second) && kv.first != "used") {
            /* an empty string that has a tail is written: the tail follows its end */
            const TomlValue *tail = toml_find(table, kv.first + "_tail");

            if (kv.second.type != TomlValue::Type::string || !tail || toml_zero(*tail)) {
                continue;
            }
        }
        snprintf(key, sizeof(key), "%-19s = ", kv.first.c_str());
        out += key + value_text(kv.second) + "\n";
    }
    return out;
}

std::string content_slug(const std::string &name)
{
    std::string out;

    for (size_t i = 0; i < name.size() && name[i] && out.size() < 30; i++) {
        const unsigned char c = (unsigned char)name[i];

        if (std::isalnum(c) && c < 0x80) {
            out += (char)std::tolower(c);
        } else if (!out.empty() && out.back() != '-') {
            out += '-';
        }
    }
    while (!out.empty() && out.back() == '-') {
        out.pop_back();
    }
    return out.empty() ? "unnamed" : out;
}

std::string content_file_name(int width, int number, const std::string &name)
{
    char num[32];

    snprintf(num, sizeof(num), "%0*d", width, number);
    return std::string(num) + "-" + content_slug(name) + ".toml";
}

std::string chunk_toml(int cx, int cy, const std::function<ChunkTile(int, int)> &tile, bool &empty)
{
    static const char *const NAMES[4] = {"sprite", "fsprite", "flags", "zone"};
    std::string layer[4];
    bool zoned = false;

    empty = true;
    for (int l = 0; l < 4; l++) {
        layer[l] = std::string(NAMES[l]) + " = [\n";
    }
    for (int y = 0; y < CHUNK_TILES; y++) {
        std::string row[4] = {"  [", "  [", "  [", "  ["};

        for (int x = 0; x < CHUNK_TILES; x++) {
            const ChunkTile t = tile(x, y);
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
    const int x0 = cx * CHUNK_TILES, y0 = cy * CHUNK_TILES;

    return "# map chunk " + std::to_string(cx) + "," + std::to_string(cy) + ": tiles x " + std::to_string(x0) + ".." +
           std::to_string(x0 + CHUNK_TILES - 1) + ", y " + std::to_string(y0) + ".." +
           std::to_string(y0 + CHUNK_TILES - 1) + " (each row x first); flags: the built-in bits 0-31" +
           (zoned ? "; zone: the weather zone" : "") + "\n" + layer[0] + "]\n" + layer[1] + "]\n" + layer[2] + "]\n" +
           (zoned ? layer[3] + "]\n" : "");
}

std::string chunk_file_name(int cx, int cy)
{
    char name[32];

    snprintf(name, sizeof(name), "%02d-%02d.toml", cx, cy);
    return name;
}
