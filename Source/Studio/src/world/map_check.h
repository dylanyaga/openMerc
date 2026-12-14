/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Looking for mistakes in the map as a whole: pictures that are missing, zones that do not exist, NPCs standing in
   walls or on each other, areas with the same name. The server loads most of these without complaint and they only
   show in the game. */
#ifndef STUDIO_MAP_CHECK_H
#define STUDIO_MAP_CHECK_H

#include <string>
#include <vector>
#include "gfx/sprite_files.h"
#include "world/map_data.h"

struct MapIssue {
    std::string text;
    int x = -1, y = -1; /* a tile to go to, or -1 */
};

/* the problems found, at most `limit`; without `files` the sprite checks are left out */
std::vector<MapIssue> check_map(const MapData &map, const SpriteFiles *files, size_t limit = 500);

#endif
