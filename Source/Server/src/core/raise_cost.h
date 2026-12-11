/*
 * RaiseCost: the experience points it costs to raise a value by one,
 * from its current value v and its difficulty (the [3] entry of an
 * attribute, hitpoints, endurance, mana or skill: 1 = easy .. 4 = hard).
 * Character::raise_* and lower_* (game/characters/stats.cpp) pay or take back these;
 * the item and NPC code adds them up to rate characters.
 */
#ifndef OPENMERC_RAISE_COST_H
#define OPENMERC_RAISE_COST_H

#include "core/gendefs.h"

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
    return max(v, v * v * v * diff / 40);
}

} // namespace RaiseCost

#endif
