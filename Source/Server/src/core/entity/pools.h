/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The three pools of points a character spends: hitpoints, endurance and
 * mana. What concerns all three alike goes over POOLS (Character::left(),
 * full(), refill()).
 */
#ifndef OPENMERC_ENTITY_POOLS_H
#define OPENMERC_ENTITY_POOLS_H

#include "core/data.h"

struct Pool {
    int character::*left;                          /* what is left, in thousandths of a point */
    unsigned short (character::*most)[STAT_PARTS]; /* the value that says how many points there are at most */
    short (item::*of_item)[3];                     /* what an item gives to it */
};

inline constexpr Pool HITPOINTS{&character::a_hp, &character::hp, &item::hp};
inline constexpr Pool ENDURANCE{&character::a_end, &character::end, &item::end};
inline constexpr Pool MANA{&character::a_mana, &character::mana, &item::mana};
inline constexpr Pool POOLS[] = {HITPOINTS, ENDURANCE, MANA};

#endif
