/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The groups the template lists are cut into (the server's web editor has the same lists), so a template is found
   among thousands: characters by what they are, items by what they do. */
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "Common/sprite_numbers.h"
#include "world/map_data.h"

enum class CharGroup {
    All,
    Monsters,    /* Grolms, gargoyles, ice gargoyles */
    NonMonsters, /* not of the monster kindred */
    Named,       /* people with a name of their own: not a monster, not a generic Guard or Janitor */
    Good,        /* not a monster and not evil (alignment 0 and up) */
    Placed,      /* NPCs on the map are of this kind */
    Unplaced     /* none is: the players' classes, what the game or a spawner calls up, leftovers */
};
inline constexpr int CHAR_GROUPS = 7;
const char *char_group_name(CharGroup g);
/* `placed`: NPCs of this kind are on the map */
bool in_char_group(const Npc &n, CharGroup g, bool placed, const NumberedSprites &sprites);

/* the drivers some template uses, by number (0 = none is left out) */
std::vector<int> drivers_in_use(const std::vector<ItemTemplate> &templates);
