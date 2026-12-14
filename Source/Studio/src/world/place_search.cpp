/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/place_search.h"
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace {

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

} // namespace

std::vector<GotoHit> goto_find(const MapData &map, const std::string &query, size_t limit)
{
    std::vector<GotoHit> hits;
    int x, y;
    char rest;

    if ((sscanf(query.c_str(), "%d , %d %c", &x, &y, &rest) == 2 ||
         sscanf(query.c_str(), "%d %d %c", &x, &y, &rest) == 2) &&
        MapData::inside(x, y)) {
        GotoHit h;

        h.kind = GotoHit::Kind::Tile;
        h.x = x;
        h.y = y;
        h.label = "Tile " + std::to_string(x) + ", " + std::to_string(y);
        hits.push_back(h);
        return hits;
    }
    const std::string want = lower(query);

    if (want.empty()) {
        return hits;
    }
    for (size_t i = 0; i < map.areas.size() && hits.size() < limit; i++) {
        const Area &a = map.areas[i];

        if (lower(a.name).find(want) != std::string::npos) {
            GotoHit h;

            h.kind = GotoHit::Kind::Area;
            h.index = (int)i;
            h.x = (a.x1 + a.x2) / 2;
            h.y = (a.y1 + a.y2) / 2;
            h.label = "Area: " + a.name;
            hits.push_back(h);
        }
    }
    for (size_t i = 0; i < map.npcs.size() && hits.size() < limit; i++) {
        const Npc &n = map.npcs[i];

        if (!n.deleted && n.on_map() &&
            (lower(n.name).find(want) != std::string::npos || std::to_string(n.number) == want)) {
            GotoHit h;

            h.kind = GotoHit::Kind::Npc;
            h.index = (int)i;
            h.x = n.x;
            h.y = n.y;
            h.label = "NPC " + std::to_string(n.number) + ": " + n.name + " (" + std::to_string(n.x) + ", " +
                      std::to_string(n.y) + ")";
            hits.push_back(h);
        }
    }
    for (size_t i = 0; i < map.items.size() && hits.size() < limit; i++) {
        const PlacedItem &it = map.items[i];

        if (!it.deleted && (lower(it.name).find(want) != std::string::npos || std::to_string(it.number) == want)) {
            GotoHit h;

            h.kind = GotoHit::Kind::Item;
            h.index = (int)i;
            h.x = it.x;
            h.y = it.y;
            h.label = "Item " + std::to_string(it.number) + ": " + it.name + " (" + std::to_string(it.x) + ", " +
                      std::to_string(it.y) + ")";
            hits.push_back(h);
        }
    }
    return hits;
}
