/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/item_flags.h"

const std::vector<ItemFlagInfo> &item_flag_table()
{
    static const std::vector<ItemFlagInfo> table = {
            {0, "MOVEBLOCK", "blocks walking"},
            {1, "SIGHTBLOCK", "blocks the line of sight"},
            {2, "TAKE", "can be picked up"},
            {3, "MONEY", "is money"},
            {4, "LOOK", "has a look text"},
            {5, "LOOKSPECIAL", "has a special look routine"},
            {6, "SPELL", "is a spell"},
            {7, "NOREPAIR", "cannot be repaired"},
            {8, "ARMOR", "a piece of armor"},
            {9, "USE", "can be used"},
            {10, "USESPECIAL", "has a special use routine"},
            {11, "SINGLEAGE", "does not use the second age even if active"},
            {12, "SHOPDESTROY", "destroyed when sold to a shop"},
            {13, "UPDATE", "updated from its template"},
            {14, "ALWAYSEXP1", "expires even when not lying in the open and when not active"},
            {15, "ALWAYSEXP2", "expires even when active"},
            {16, "WP_SWORD", "weapon: sword"},
            {17, "WP_DAGGER", "weapon: dagger"},
            {18, "WP_AXE", "weapon: axe"},
            {19, "WP_STAFF", "weapon: staff"},
            {20, "WP_TWOHAND", "weapon: two-handed sword"},
            {21, "USEDESTROY", "using it destroys the object"},
            {22, "USEACTIVATE", "can be turned on"},
            {23, "USEDEACTIVATE", "can be turned off"},
            {24, "MAGIC", "is magical"},
            {25, "MISC", "neither weapon nor armor nor magical"},
            {26, "REACTIVATE", "reactivates whenever it expires"},
            {27, "PERMSPELL", "permanent spell (may take mana to keep up)"},
            {28, "UNIQUE", "unique item"},
            {29, "DONATE", "auto-donated"},
            {30, "LABYDESTROY", "destroyed when leaving the labyrinth"},
            {31, "NOMARKET", "the price is not changed by the market"},
            {32, "HIDDEN", "hard to see, data[9] is the difficulty"},
            {33, "STEPACTION", "special routine when stepped on"},
            {34, "NODEPOT", "cannot be stored in the depot"},
            {35, "LIGHTAGE", "ages faster when exposed to light"},
            {36, "EXPIREPROC", "special procedure for expiring"},
            {37, "IDENTIFIED", "has been identified"},
            {38, "NOEXPIRE", "does not expire"},
            {39, "SOULSTONE", "enhanced by a soulstone"},
    };
    return table;
}

uint64_t unnamed_item_flags(uint64_t flags)
{
    for (const ItemFlagInfo &f : item_flag_table()) {
        flags &= ~(1ull << f.bit);
    }
    return flags;
}
