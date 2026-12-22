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
 * The twelve places of the equipment as the Character window shows them: two
 * columns of six on either side of the character. Place n is in column n % 2,
 * row n / 2.
 */
#ifndef OPENMERC_CLIENT_EQUIPMENT_H
#define OPENMERC_CLIENT_EQUIPMENT_H

#include "Common/character_codes.h"

struct EquipPlace {
    int worn;            /* what is worn there: worn[WN_*] */
    int placement;       /* what may be worn there: PL_* */
    const char *name[2]; /* what an empty one is called, in one line or two */
};

inline constexpr EquipPlace equip_places[] = {
        {WN_HEAD, PL_HEAD, {"Head"}},
        {WN_CLOAK, PL_CLOAK, {"Back"}},
        {WN_BODY, PL_BODY, {"Body"}},
        {WN_ARMS, PL_ARMS, {"Arms"}},
        {WN_NECK, PL_NECK, {"Neck"}},
        {WN_BELT, PL_BELT, {"Belt"}},
        {WN_RHAND, PL_WEAPON, {"Right", "Hand"}},
        {WN_LHAND, PL_SHIELD, {"Left", "Hand"}},
        {WN_RRING, PL_RING, {"Right", "Ring"}},
        {WN_LRING, PL_RING, {"Left", "Ring"}},
        {WN_LEGS, PL_LEGS, {"Legs"}},
        {WN_FEET, PL_FEET, {"Feet"}},
};
inline constexpr int EQUIP_PLACES = sizeof(equip_places) / sizeof(equip_places[0]);

/* whether the place takes nothing now: what the player holds does not go there, or a two-handed weapon needs it */
bool equip_blocked(const EquipPlace &place); /* (inventory.cpp) */

#endif
