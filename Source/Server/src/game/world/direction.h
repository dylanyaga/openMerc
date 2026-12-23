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
 * The eight facings (DX_*, Common/character_codes.h) as steps on the map: the one place that says which way is
 * which. 0 is no facing; everything here takes it and answers "nowhere".
 */
#ifndef OPENMERC_DIRECTION_H
#define OPENMERC_DIRECTION_H

#include "Common/character_codes.h"

struct Step {
    int dx, dy;

    constexpr bool diagonal() const
    {
        return dx && dy;
    }
};

constexpr bool is_direction(int dir)
{
    return dir >= DX_RIGHT && dir <= DX_RIGHTDOWN;
}

/* right, left, up, down: one can only act that way */
constexpr bool is_straight(int dir)
{
    return dir >= DX_RIGHT && dir <= DX_DOWN;
}

/* one tile that way; {0, 0} for no facing */
constexpr Step step_to(int dir)
{
    constexpr Step steps[] = {{0, 0}, {1, 0}, {-1, 0}, {0, -1}, {0, 1}, {-1, -1}, {-1, 1}, {1, -1}, {1, 1}};

    return steps[is_direction(dir) ? dir : 0];
}

/* the facing of the eight for a way dx, dy of any length; -1 for none */
constexpr int direction_of(int dx, int dy)
{
    constexpr int by_sign[3][3] = {
            {DX_LEFTUP, DX_LEFT, DX_LEFTDOWN}, {DX_UP, -1, DX_DOWN}, {DX_RIGHTUP, DX_RIGHT, DX_RIGHTDOWN}};

    return by_sign[(dx > 0) - (dx < 0) + 1][(dy > 0) - (dy < 0) + 1];
}

/* the eight facings round the compass, counter-clockwise, and a facing's place among them */
inline constexpr int COMPASS[8] = {DX_RIGHT, DX_RIGHTUP, DX_UP, DX_LEFTUP, DX_LEFT, DX_LEFTDOWN, DX_DOWN, DX_RIGHTDOWN};

constexpr int compass_index(int dir)
{
    constexpr int index[] = {-1, 0, 4, 2, 6, 3, 5, 1, 7};

    return index[is_direction(dir) ? dir : 0];
}

/* how many eighths of a turn from one facing to another, the short way round; from no facing 99, to none 3 */
constexpr int turns_between(int from, int to)
{
    if (from == to) {
        return 0;
    }
    if (!is_direction(from)) {
        return 99;
    }
    if (!is_direction(to)) {
        return 3;
    }
    const int around = (compass_index(to) - compass_index(from) + 8) % 8;

    return around > 4 ? 8 - around : around;
}

#endif
