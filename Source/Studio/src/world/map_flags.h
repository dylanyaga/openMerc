/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The map's built-in flag bits (Server/src/core/data.h MF_*): names for the editor. */
#ifndef STUDIO_MAP_FLAGS_H
#define STUDIO_MAP_FLAGS_H

#include <cstdint>
#include <string>
#include <vector>

struct FlagInfo {
    int bit;
    const char *name;
    const char *meaning;
    unsigned char r, g, b; /* the colour the map tints the flag with */
};

/* the named bits in order */
const std::vector<FlagInfo> &map_flag_table();

/* "MOVEBLOCK, INDOORS, bit 12": the set bits of a tile's flags */
std::string flag_names(uint32_t flags);

/* a tree (it stays when the walls are hidden: it blocks sight, but is no wall) */
bool is_tree_sprite(int sprite);

/* the object sprite of a tile is a wall for hiding: it blocks sight and is no tree */
bool is_wall(int object_sprite, uint32_t tile_flags);
/* the low sprite the game draws for a wall when walls are hidden (F6): the sprite after it */
inline int hidden_wall_sprite(int wall_sprite)
{
    return wall_sprite + 1;
}

#endif
