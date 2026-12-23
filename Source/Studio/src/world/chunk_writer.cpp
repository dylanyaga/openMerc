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

                return ChunkTile{t.sprite,  t.fsprite, t.flags,  t.zone,  t.decor,
                                 t.decor_x, t.decor_y, t.item_x, t.item_y};
            },
            empty);
}
