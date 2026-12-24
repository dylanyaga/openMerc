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
#include "Common/flags.h"
#include "Common/toml.h"
#include "gfx/sprite_files.h"
#include "world/map_data.h"
#include "world/text_search.h"

bool ArtLibrary::load(const std::string &dir, std::string &err)
{
    const std::filesystem::path path = std::filesystem::path(dir) / "art.toml";
    std::ifstream in(path, std::ios::binary);

    entries.clear();
    if (!in) {
        return true;
    }
    std::stringstream text;

    text << in.rdbuf();
    if (!art_from_toml(text.str(), entries, err)) {
        err = path.string() + ": " + err;
        return false;
    }
    return true;
}

bool ArtLibrary::save(const std::string &dir, std::string &err) const
{
    namespace fs = std::filesystem;
    const fs::path path = fs::path(dir) / "art.toml", temp = fs::path(dir) / "art.toml.tmp";
    {
        std::ofstream out(temp, std::ios::binary);

        out << art_toml(entries);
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
        if (a.has(nr)) {
            return &a;
        }
    }
    return nullptr;
}

std::vector<std::string> art_uses(const MapData &map, const Art &art)
{
    std::vector<std::string> out;
    const auto ours = [&art](int64_t nr) {
        return art.has((int)nr);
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

std::vector<Scenery> scenery(const ArtLibrary &art, const std::string &want)
{
    const std::string lower = lower_text(want);
    std::vector<Scenery> out;

    for (size_t i = 0; i < art.entries.size(); i++) {
        const Art &a = art.entries[i];

        for (int k = 0; a.kind == ArtKind::Wall && k < a.count; k += 2) {
            const int sprite = a.first + k;
            const std::string name = a.count > 2 ? a.name + " " + std::to_string(k / 2 + 1) : a.name;

            if (want.empty() || has_text(name, lower) || std::to_string(sprite) == want) {
                out.push_back({name, sprite, a.blocks, (int)i});
            }
        }
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const Scenery &a, const Scenery &b) { return lower_text(a.name) < lower_text(b.name); });
    return out;
}

const char *blocks_text(uint32_t blocks)
{
    static const char *const TEXTS[] = {"blocks nothing", "blocks the way", "blocks the sight",
                                        "blocks the way and the sight"};

    return TEXTS[(blocks & MF_MOVEBLOCK ? 1 : 0) + (blocks & MF_SIGHTBLOCK ? 2 : 0)];
}

std::vector<int> terrain_sprites(const ArtLibrary &art, bool foreground, const std::vector<int> &used,
                                 const std::vector<int> &spare)
{
    std::vector<int> out;
    const ArtKind mine = foreground ? ArtKind::Wall : ArtKind::Floor;

    /* the game's own scenery has names too, but it is no news: it stays where the map's use puts it */
    const auto is_added = [](const Art &a) {
        return a.first >= FIRST_NEW_SPRITE;
    };

    for (size_t i = art.entries.size(); i-- > 0;) {
        const Art &a = art.entries[i];

        for (int k = 0; is_added(a) && a.kind == mine && k < a.count; k += foreground ? 2 : 1) {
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

        if (!a || !is_added(*a) || (a->kind != ArtKind::Floor && a->kind != ArtKind::Wall)) {
            out.push_back(nr);
        }
    }
    return out;
}
