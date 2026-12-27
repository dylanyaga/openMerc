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
#include "Common/sprite_numbers.h"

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

/* the foreground of a tile is a wall: it blocks sight and is no tree */
bool is_wall(const NumberedSprites &sprites, int foreground, uint32_t tile_flags);

#endif
