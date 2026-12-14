/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Finding a place on the map by its tile, or an area, item or NPC by name or number (for "Go to"). */
#ifndef STUDIO_PLACE_SEARCH_H
#define STUDIO_PLACE_SEARCH_H

#include <string>
#include <vector>
#include "world/map_data.h"

struct GotoHit {
    enum class Kind {
        Tile,
        Area,
        Item,
        Npc
    } kind = Kind::Tile;
    int index = -1; /* into map.areas, map.items or map.npcs */
    int x = 0, y = 0;
    std::string label;
};

/* the places that fit the query: "x,y" or "x y" is a tile; any other text matches area names, item and NPC names, and
   an item's or NPC's number; at most `limit` */
std::vector<GotoHit> goto_find(const MapData &map, const std::string &query, size_t limit = 40);

#endif
