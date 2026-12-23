/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/art_library.h"
#include <algorithm>

#include <filesystem>
#include <fstream>
#include <sstream>
#include "Common/toml.h"
#include "world/map_data.h"

namespace {

const char *const KINDS[] = {"object", "floor", "wall", "character"};
constexpr int KIND_COUNT = (int)(sizeof(KINDS) / sizeof(KINDS[0]));

std::string quoted(const std::string &s)
{
    return toml_quote((const unsigned char *)s.data(), s.size());
}

} // namespace

const char *art_kind_name(ArtKind k)
{
    return KINDS[(int)k];
}

bool ArtLibrary::load(const std::string &dir, std::string &err)
{
    const std::filesystem::path path = std::filesystem::path(dir) / "art.toml";
    std::ifstream in(path, std::ios::binary);

    entries.clear();
    if (!in) {
        return true;
    }
    std::stringstream text;
    TomlTable table;

    text << in.rdbuf();
    if (!toml_parse(text.str(), table, err)) {
        err = path.string() + ": " + err;
        return false;
    }
    const TomlValue *all = toml_find(table, "art");

    for (const TomlValue &row : all ? all->array : std::vector<TomlValue>()) {
        const std::vector<TomlValue> &v = row.array;
        Art a;
        int kind = 0;

        if (v.size() == 5) {
            while (kind < KIND_COUNT && v[1].string != KINDS[kind]) {
                kind++;
            }
        }
        if (v.size() != 5 || kind == KIND_COUNT || v[2].integer <= 0 || v[3].integer <= 0) {
            err = path.string() + ": an entry is [name, kind, first, count, status]";
            entries.clear();
            return false;
        }
        a.name = v[0].string;
        a.kind = (ArtKind)kind;
        a.first = (int)v[2].integer;
        a.count = (int)v[3].integer;
        a.status = (int)v[4].integer;
        entries.push_back(a);
    }
    return true;
}

bool ArtLibrary::save(const std::string &dir, std::string &err) const
{
    namespace fs = std::filesystem;
    const fs::path path = fs::path(dir) / "art.toml", temp = fs::path(dir) / "art.toml.tmp";
    std::string text =
            "# the art added with Studio: name, kind, first sprite number, numbers held, animation\nart = [\n";

    for (const Art &a : entries) {
        text += "  [" + quoted(a.name) + ", " + quoted(art_kind_name(a.kind)) + ", " + std::to_string(a.first) + ", " +
                std::to_string(a.count) + ", " + std::to_string(a.status) + "],\n";
    }
    text += "]\n";
    {
        std::ofstream out(temp, std::ios::binary);

        out << text;
        if (!out.flush()) {
            err = temp.string() + ": cannot write";
            return false;
        }
    }
    std::error_code ec;

    fs::rename(temp, path, ec);
    if (ec) {
        err = path.string() + ": " + ec.message();
        return false;
    }
    return true;
}

const Art *ArtLibrary::at(int nr) const
{
    for (const Art &a : entries) {
        if (nr >= a.first && nr < a.first + a.count) {
            return &a;
        }
    }
    return nullptr;
}

std::vector<std::string> art_uses(const MapData &map, const Art &art)
{
    std::vector<std::string> out;
    const auto ours = [&art](int64_t nr) {
        return nr >= art.first && nr < art.first + art.count;
    };
    const auto draws = [&ours](const TomlTable &t) {
        const TomlValue *s = toml_find(t, "sprite");

        if (!s) {
            return false;
        }
        if (s->type != TomlValue::Type::array) {
            return ours(s->integer);
        }
        for (const TomlValue &v : s->array) {
            if (ours(v.integer)) {
                return true;
            }
        }
        return false;
    };
    int tiles = 0, items = 0;

    for (int y = 0; y < MAP_SIZE; y++) {
        for (int x = 0; x < MAP_SIZE; x++) {
            const Tile &t = map.at(x, y);

            tiles += ours(t.sprite) || ours(t.fsprite) || ours(t.decor);
        }
    }
    if (tiles) {
        out.push_back(std::to_string(tiles) + " map tiles");
    }
    for (const PlacedItem &it : map.items) {
        items += draws(it.table);
    }
    if (items) {
        out.push_back(std::to_string(items) + " placed items");
    }
    for (const ItemTemplate &t : map.item_templates) {
        if (draws(t.table)) {
            out.push_back("item template " + std::to_string(t.number) + "  " + t.name);
        }
    }
    for (const Npc &n : map.npcs) {
        if (draws(n.table)) {
            out.push_back("character " + std::to_string(n.number) + "  " + n.name);
        }
    }
    return out;
}

std::vector<int> terrain_sprites(const ArtLibrary &art, bool foreground, const std::vector<int> &used,
                                 const std::vector<int> &spare)
{
    std::vector<int> out;
    const ArtKind mine = foreground ? ArtKind::Wall : ArtKind::Floor;

    for (size_t i = art.entries.size(); i-- > 0;) {
        const Art &a = art.entries[i];

        for (int k = 0; a.kind == mine && k < a.count; k += foreground ? 2 : 1) {
            out.push_back(a.first + k);
        }
    }
    const std::vector<int> added = out;

    for (const int nr : used) {
        if (std::find(added.begin(), added.end(), nr) == added.end()) {
            out.push_back(nr);
        }
    }
    for (const int nr : spare) {
        const Art *a = art.at(nr);

        if (!a || (a->kind != ArtKind::Floor && a->kind != ArtKind::Wall)) {
            out.push_back(nr);
        }
    }
    return out;
}
