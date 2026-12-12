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
 * Where an NPC that can't reach its goal tries next (driver.cpp): a spot
 * offset from the goal by -2..2 on each axis, taken from a counter's
 * base-5 digits (x the last digit, y the next).
 */
#ifndef OPENMERC_FRUST_H
#define OPENMERC_FRUST_H

/* the offset for one base-5 digit: 0, 1, -1, 2, -2 (digits' last digit) */
inline int frust_off(int digits)
{
    switch (digits % 5) {
    case 0:
        return 0;
    case 1:
        return 1;
    case 2:
        return -1;
    case 3:
        return 2;
    case 4:
        return -2;
    default:
        return 0;
    }
}

/* the x and y offsets for counter f */
inline int frust_x(int f)
{
    return frust_off(f);
}

inline int frust_y(int f)
{
    return frust_off(f / 5);
}

#endif
