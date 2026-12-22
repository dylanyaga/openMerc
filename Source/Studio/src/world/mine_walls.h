/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The mine walls a placed item needs standing (a skull before it spawns, a flower before it comes back): their tiles
   are kept one to a data slot, from the slot its kind says to the last, up to the first 0. */
#ifndef STUDIO_MINE_WALLS_H
#define STUDIO_MINE_WALLS_H

#include <utility>
#include <vector>
#include "world/map_data.h"

/* a tile as the server keeps it in one number: x + y * MAP_SIZE */
int encode_position(int x, int y);
std::pair<int, int> decode_position(int stored);

/* the first of the slots that hold mine walls in an item of this driver, -1 = none */
int mine_walls_slot(int driver);
/* the walls the item needs (none for a kind that keeps something else in those slots) */
std::vector<std::pair<int, int>> mine_walls(const TomlTable &item);
/* writes them back, the slots after them cleared; nothing for a kind without walls */
void set_mine_walls(TomlTable &item, const std::vector<std::pair<int, int>> &walls);
/* whether a fast mine wall item stands on the tile (the saved content may hold a wall that was mined away) */
bool mine_wall_stands(const MapData &map, int x, int y);

#endif
