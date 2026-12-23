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
 * The names Studio's forms show (Common/labels.h): the old web editor's names for the worn places (acct.c), and the item
 * drivers' from itemdrivers.h.
 */
#include "Common/labels.h"

const char *const label_worn[MAXWORN] = {
        "Head",      "Neck",       "Body", "Arms", "Belt", "Legs", "Feet", "Left Hand", "Right Hand", "Cloak",
        "Left Ring", "Right Ring", "",     "",     "",     "",     "",     "",          "",           "",
};

/* the generic names the "named" list leaves out (acct.c bad_names) */
const char *const label_generic_names[56] = {
        "Guard",
        "Janitor",
        "Peacekeeper",
        "Merchant",
        "Barkeeper",
        "Cityguard",
        "Librarian",
        "Amazon",
        "Swordsman",
        "Thief",
        "Adventurer",
        "Tower Guard",
        "Tower Ratling",
        "Tower Greenling",
        "Tower Skeleton",
        "Tower Seyan'Du",
        "Tower Warrior",
        "Tower Sorceress",
        "Golem",
        "Ghost",
        "Gatekeeper",
        "Skeleton",
        "Outlaw",
        "Manager",
        "Lizard Youngster",
        "Lizard Youth",
        "Lizard Worker",
        "Lizard Fighter",
        "Lizard Warrior",
        "Lizard Mage",
        "Bartender",
        "Spellcaster",
        "Spellcaster Guard",
        "Keeper",
        "Knight",
        "Undead",
        "Spider",
        "Robber",
        "Undead Lord",
        "Lord",
        "Flame",
        "Lizard Knight",
        "Lizard Archmage",
        "Undead King",
        "Spellcaster Lord",
        "Tower Arch-Templar",
        "Tower Arch-Harakim",
        "Lizard Defender",
        "Elite Lizard Guard",
        "Mage",
        "Archmage",
        "Swindler",
        "Sea Golem",
        "Barbaric Fighter",
        "Lizard Attacker",
        "Lizard Necromancer",
};

/* the item drivers: generated from Common/itemdrivers.h at build time */
#include "driver_info.inc"
