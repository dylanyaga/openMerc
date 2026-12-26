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
 * The races and classes a player can be (KIN_*, Common/flags.h), by name.
 */
#ifndef OPENMERC_CORE_RACES_H
#define OPENMERC_CORE_RACES_H

#include "Common/flags.h"

struct Race {
    unsigned int kin;
    const char *name;   /* the lists on the web site */
    const char *a_name; /* in a sentence: "a Templar" */
};

inline constexpr Race RACES[] = {{KIN_MERCENARY, "Mercenary", "a Mercenary"},
                                 {KIN_TEMPLAR, "Templar", "a Templar"},
                                 {KIN_HARAKIM, "Harakim", "a Harakim"},
                                 {KIN_SEYAN_DU, "Seyan'Du", "a Seyan'Du"},
                                 {KIN_ARCHTEMPLAR, "Archtemplar", "an Arch Templar"},
                                 {KIN_ARCHHARAKIM, "Archharakim", "an Arch Harakim"},
                                 {KIN_SORCERER, "Sorcerer", "a Sorcerer"},
                                 {KIN_WARRIOR, "Warrior", "a Warrior"}};

/* the one of this kindred; nullptr for none (a monster) */
constexpr const Race *race_of(unsigned int kindred)
{
    for (const Race &race : RACES) {
        if (kindred & race.kin) {
            return &race;
        }
    }
    return nullptr;
}

#endif
