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
 * The experience a creature is worth (its points_tot): what a character of ordinary talent would have paid for its
 * attributes, pools and skills. The server gives it to what it makes, Studio to the NPCs it scales.
 */
#ifndef OPENMERC_COMMON_CREATURE_EXPERIENCE_H
#define OPENMERC_COMMON_CREATURE_EXPERIENCE_H

#include <stdint.h>

#include "Common/raise_cost.h"
#include "Common/sizes.h"

/* the bare values */
struct CreatureValues {
    int attrib[MAXATTRIB] = {};
    int hp = 0, end = 0, mana = 0;
    int skill[MAXSKILL] = {};
};

constexpr int64_t creature_experience(const CreatureValues &c)
{
    const auto raised = [](int from, int to, int (*cost)(int, int), int diff) {
        int64_t points = 0;

        for (int v = from; v < to; v++) {
            points += cost(v, diff);
        }
        return points;
    };
    int64_t points = raised(50, c.hp, RaiseCost::hp, 3) + raised(50, c.end, RaiseCost::end, 2) +
                     raised(50, c.mana, RaiseCost::mana, 3);

    for (const int v : c.attrib) {
        points += raised(10, v, RaiseCost::attrib, 3);
    }
    for (const int v : c.skill) {
        points += raised(1, v, RaiseCost::skill, 2);
    }
    return points;
}

#endif
