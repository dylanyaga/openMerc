/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/sprite_ids.h"

#include <algorithm>
#include <cstdlib>
#include <set>

#include "Common/quote.h"
#include "Common/sprite_numbers.h"

namespace {

const RecordField *sprite_field(const std::string &key, const RecordField *fs, size_t n)
{
    const RecordField *const f = std::find_if(fs, fs + n, [&key](const RecordField &r) { return key == r.column; });

    return f != fs + n && f->elem == Elem::sprite ? f : nullptr;
}

std::string at_line(const TomlValue &v)
{
    return v.line ? "line " + std::to_string(v.line) + ": " : "";
}

bool is_text(const TomlValue &v)
{
    return v.type == TomlValue::Type::string;
}

} // namespace

SpriteIds ids_in(const NumberedSprites &sprites)
{
    const auto name = [&sprites](int number) {
        const auto line = sprites.names().find(number);

        return line == sprites.names().end() ? std::string() : line->second;
    };

    return {name, [&sprites, name](const std::string &wanted) {
                const int number = sprites.number_of(wanted);

                return number && name(number) == wanted ? number : 0;
            }};
}

bool sprites_to_names(TomlTable &t, const RecordField *fs, size_t n, const SpriteIds &ids, std::string &err)
{
    bool all = true;

    for (auto &[key, value] : t) {
        if (!sprite_field(key, fs, n)) {
            continue;
        }
        const bool list = value.type == TomlValue::Type::array;

        for (size_t i = 0; i < (list ? value.array.size() : 1); i++) {
            TomlValue &v = list ? value.array[i] : value;
            const std::string name = v.integer ? ids.name((int)v.integer) : "";

            if (v.integer && name.empty()) {
                err = all ? key + ": sprite " + std::to_string(v.integer) + " has no name" : err;
                all = false;
                continue;
            }
            v = TomlValue();
            v.type = TomlValue::Type::string;
            v.string = name;
        }
    }
    return all;
}

bool sprites_to_numbers(TomlTable &t, const RecordField *fs, size_t n, const SpriteIds &ids, std::string &err)
{
    for (auto &[key, value] : t) {
        const RecordField *const f = sprite_field(key, fs, n);

        if (!f) {
            continue;
        }
        const bool list = f->kind == Kind::arr;

        if (list ? value.type != TomlValue::Type::array || value.array.size() != f->count ||
                            !std::ranges::all_of(value.array, is_text)
                 : !is_text(value)) {
            err = at_line(value) + key + ": expected " +
                  (list ? "the names of " + std::to_string(f->count) + " sprites (\"\" for none)"
                        : std::string("the name of a sprite"));
            return false;
        }
        for (size_t i = 0; i < f->count; i++) {
            TomlValue &v = list ? value.array[i] : value;
            const int number = v.string.empty() ? 0 : ids.number(v.string);

            if (!number && !v.string.empty()) {
                err = at_line(v) + key + ": there is no sprite " + v.string;
                return false;
            }
            const int line = v.line;

            v = TomlValue();
            v.line = line;
            v.integer = number;
        }
    }
    return true;
}

std::string legend_toml(const MapLegend &legend)
{
    std::string text =
            "# What the numbers of the sprites in the files of the map stand for. They mean nothing outside this "
            "folder.\n";

    for (const auto &[number, name] : legend) {
        text += std::to_string(number) + " = " + toml_quote(name) + "\n";
    }
    return text;
}

bool legend_from_toml(const TomlTable &t, MapLegend &legend, std::string &err)
{
    std::set<std::string> named;

    legend.clear();
    for (const auto &[key, value] : t) {
        const bool digits = key.size() <= 5 && std::ranges::all_of(key, [](char c) { return c >= '0' && c <= '9'; });
        const int number = digits ? std::atoi(key.c_str()) : 0;

        if (number < 1 || number > ITEM_SPRITE_MAX || !is_text(value) || value.string.empty()) {
            err = at_line(value) + key + ": expected a number from 1 to " + std::to_string(ITEM_SPRITE_MAX) +
                  " and the name of a sprite";
            return false;
        }
        if (!legend.emplace(number, value.string).second || !named.insert(value.string).second) {
            err = at_line(value) + key + ": the number or " + value.string + " has a line already";
            return false;
        }
    }
    return true;
}

bool MapReader::use(const MapLegend &legend, const SpriteIds &ids, std::string &err)
{
    number_.assign(ITEM_SPRITE_MAX + 1, 0);
    for (const auto &[number, name] : legend) {
        const int ours = ids.number(name);

        if (!ours) {
            err = std::to_string(number) + ": there is no sprite " + name;
            return false;
        }
        number_[(size_t)number] = ours;
    }
    return true;
}

bool MapReader::translate(std::vector<ChunkTile> &tiles, std::string &err) const
{
    const auto ours = [&](auto &sprite, const char *layer) {
        const auto theirs = (unsigned long long)sprite;

        if (!theirs) {
            return true;
        }
        sprite = theirs < number_.size() ? number_[(size_t)theirs] : 0;
        if (!sprite) {
            err = std::string(layer) + ": " + MAP_LEGEND_FILE + " has no line for " + std::to_string(theirs);
        }
        return sprite != 0;
    };

    return std::ranges::all_of(tiles, [&ours](ChunkTile &t) {
        return ours(t.sprite, "sprite") && ours(t.fsprite, "fsprite") && ours(t.decor, "decor");
    });
}

bool MapWriter::use(const std::vector<int> &used, const MapLegend &was, const SpriteIds &ids, std::string &err)
{
    std::map<std::string, int> theirs;
    std::vector<int> fresh;
    int lowest = 1;

    legend_.clear();
    number_.clear();
    for (const auto &[number, name] : was) {
        theirs[name] = number;
    }
    const auto give = [&](int ours, int number) {
        legend_[number] = ids.name(ours);
        number_[ours] = number;
    };

    for (const int ours : used) {
        const std::string name = ids.name(ours);
        const auto has = theirs.find(name);

        if (name.empty()) {
            err = "sprite " + std::to_string(ours) + " on the map has no name";
            return false;
        }
        if (has != theirs.end()) {
            give(ours, has->second);
        } else {
            fresh.push_back(ours);
        }
    }
    /* first those that can have their own number, or another might take it */
    std::erase_if(fresh, [&](int ours) {
        const bool can = !legend_.contains(ours);

        if (can) {
            give(ours, ours);
        }
        return can;
    });
    for (const int ours : fresh) {
        while (legend_.contains(lowest)) {
            lowest++;
        }
        give(ours, lowest);
    }
    return true;
}

ChunkTile MapWriter::translate(ChunkTile tile) const
{
    const auto theirs = [this](auto &sprite) {
        const auto at = number_.find((int)sprite);

        sprite = at == number_.end() ? 0 : at->second;
    };

    theirs(tile.sprite);
    theirs(tile.fsprite);
    theirs(tile.decor);
    return tile;
}

std::string rename_in_text(const std::string &text, const std::string &from, const std::string &to)
{
    const std::string quoted = "\"" + from;
    std::string out;
    size_t done = 0;

    for (size_t at = text.find(quoted); at != std::string::npos; at = text.find(quoted, at + 1)) {
        const char next = at + quoted.size() < text.size() ? text[at + quoted.size()] : 0;

        if ((next == '"' || next == '.') && (at == 0 || text[at - 1] != '\\')) {
            out += text.substr(done, at + 1 - done) + to;
            done = at + quoted.size();
        }
    }
    return out + text.substr(done);
}
