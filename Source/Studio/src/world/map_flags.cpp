/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/map_flags.h"

const std::vector<FlagInfo> &map_flag_table()
{
    static const std::vector<FlagInfo> table = {
            {0, "MOVEBLOCK", "nobody can walk here", 230, 50, 50},
            {1, "SIGHTBLOCK", "blocks the line of sight", 160, 60, 220},
            {2, "INDOORS", "indoors (no weather, no daylight)", 60, 100, 240},
            {3, "UWATER", "under water", 40, 210, 230},
            {4, "NOLAG", "no lag compensation here", 150, 150, 150},
            {5, "NOMONST", "monsters do not come here", 60, 200, 70},
            {6, "BANK", "bank: depot access", 240, 220, 40},
            {7, "TAVERN", "tavern: players may log out here", 240, 150, 40},
            {8, "NOMAGIC", "no magic", 190, 90, 240},
            {9, "DEATHTRAP", "death trap", 200, 0, 0},
            {11, "ARENA", "arena", 250, 120, 190},
            {13, "NOEXPIRE", "items lying here do not expire", 160, 235, 140},
            {14, "NOFIGHT", "no fighting", 30, 170, 160},
    };
    return table;
}

std::string flag_names(uint32_t flags)
{
    std::string s;

    for (int bit = 0; bit < 32; bit++) {
        if (!(flags & (1u << bit))) {
            continue;
        }
        const char *name = nullptr;

        for (const FlagInfo &f : map_flag_table()) {
            if (f.bit == bit) {
                name = f.name;
            }
        }
        if (!s.empty()) {
            s += ", ";
        }
        s += name ? std::string(name) : "bit " + std::to_string(bit);
    }
    return s;
}

bool is_tree_sprite(int sprite)
{
    switch (sprite) {
    case 320:
    case 356:
    case 358:
    case 360:
    case 362: /* palms */
    case 1238:
    case 884:
    case 1112:
    case 880: /* round trees */
    case 1240:
    case 882:
    case 1114: /* conifers */
    case 1116: /* bare */
        return true;
    }
    return false;
}

bool is_wall(int object_sprite, uint32_t tile_flags)
{
    return object_sprite && (tile_flags & 2) && !is_tree_sprite(object_sprite);
}
