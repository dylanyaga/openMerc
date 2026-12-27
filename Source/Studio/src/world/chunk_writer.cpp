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
#include "Common/sprite_numbers.h"

#include <cstdio>
#include <filesystem>

bool map_numbers(const MapData &map, const SpriteIds &ids, MapWriter &numbers, std::string &err)
{
    std::vector<bool> on_map(ITEM_SPRITE_MAX + 1);
    std::vector<int> used;

    for (const Tile &t : map.tiles) {
        on_map[t.sprite] = on_map[t.fsprite] = on_map[t.decor] = true;
    }
    for (int n = 1; n <= ITEM_SPRITE_MAX; n++) {
        if (on_map[(size_t)n]) {
            used.push_back(n);
        }
    }
    return numbers.use(used, map.legend, ids, err);
}

std::string chunk_text(const MapData &map, const MapWriter &numbers, int cx, int cy, bool &empty)
{
    return chunk_toml(
            cx, cy,
            [&](int x, int y) {
                const Tile &t = map.at(cx * CHUNK + x, cy * CHUNK + y);

                return numbers.translate(
                        {t.sprite, t.fsprite, t.flags, t.zone, t.decor, t.decor_x, t.decor_y, t.item_x, t.item_y});
            },
            empty);
}
