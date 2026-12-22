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
 * RaiseCost: the experience points it costs to raise a value by one,
 * from its current value v and its difficulty (the [3] entry of an
 * attribute, hitpoints, endurance, mana or skill: 1 = easy .. 4 = hard).
 * Character::raise_* and lower_* (game/characters/stats.cpp) pay or take back these;
 * the item and NPC code adds them up to rate characters; the client shows them.
 */
#ifndef OPENMERC_COMMON_RAISE_COST_H
#define OPENMERC_COMMON_RAISE_COST_H

namespace RaiseCost {

constexpr int attrib(int v, int diff)
{
    return v * v * v * diff / 20;
}

constexpr int hp(int v, int diff)
{
    return v * diff;
}

constexpr int end(int v, int diff)
{
    return v * diff / 2;
}

constexpr int mana(int v, int diff)
{
    return v * diff;
}

constexpr int skill(int v, int diff)
{
    const int cost = v * v * v * diff / 40;

    return cost > v ? cost : v;
}

} // namespace RaiseCost

#endif
