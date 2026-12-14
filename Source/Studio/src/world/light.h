/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The light the placed items give the tiles, computed as the server does it (Map::add_light): a light shines on a tile
   when the light's own sight reaches it (walls and sight-blocking items stop it, no further than LIGHTDIST tiles), and
   gives strength / (sight distance * (|dx| + |dy|)). */
#ifndef STUDIO_LIGHT_H
#define STUDIO_LIGHT_H

#include <vector>
#include "world/map_data.h"

constexpr int LIGHT_DIST = 10; /* the server's LIGHTDIST */

/* the strength of a placed item's light as the world would add it (light[1] when active, else light[0]), 0 for none */
int item_light(const PlacedItem &it);

struct LightMap {
    int x0 = 0, y0 = 0, w = 0, h = 0;
    std::vector<int> value; /* w * h, the light of each tile of the rectangle */

    /* the light of the tiles x0..x1, y0..y1 (inclusive) from every item that can reach them */
    void compute(const MapData &map, int fx0, int fy0, int fx1, int fy1);
    int at(int x, int y) const
    {
        return x < x0 || y < y0 || x >= x0 + w || y >= y0 + h ? 0 : value[(size_t)(x - x0) + (size_t)(y - y0) * w];
    }
};

#endif
