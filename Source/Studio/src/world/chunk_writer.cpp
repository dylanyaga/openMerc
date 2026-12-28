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
#include <set>

bool map_numbers(const MapData &map, const SpriteIds &ids, MapWriter &numbers, std::string &err)
{
    std::set<int> on_map;
    int last = 0; /* most tiles have the sprite of the one before them */

    for (const Tile &t : map.tiles) {
        for (const int nr : {t.sprite, t.fsprite, t.decor}) {
            if (nr && nr != last) {
                on_map.insert(last = nr);
            }
        }
    }
    return numbers.use({on_map.begin(), on_map.end()}, map.legend, ids, err);
}

std::string chunk_text(const MapData &map, const MapWriter &numbers, int cx, int cy, bool &empty)
{
    return chunk_toml(
            cx, cy,
            [&](int x, int y) {
                const Tile &t = map.at(cx * CHUNK + x, cy * CHUNK + y);

                return numbers.translate({(unsigned)t.sprite, (unsigned)t.fsprite, t.flags, t.zone, t.decor, t.decor_x,
                                          t.decor_y, t.item_x, t.item_y});
            },
            empty);
}
