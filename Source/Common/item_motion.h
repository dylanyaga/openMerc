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
 * How an item's picture moves, by its status: like a character's motion (Common/char_motion.h) the status is the frame,
 * the server tells only another motion, the client counts by itself. The numbers are in the content, the stored
 * records and on the wire. Shared by the server, the client and Studio.
 */
#ifndef OPENMERC_COMMON_ITEM_MOTION_H
#define OPENMERC_COMMON_ITEM_MOTION_H

struct ItemMotion {
    int first, statuses; /* its statuses, one for each picture; only the clock's motion has one for all */
    int pictures;
    int apart; /* between two picture numbers; 2: after each comes its lowered picture, for when walls are hidden */

    constexpr bool by_clock() const
    {
        return statuses < pictures;
    }
};

inline constexpr ItemMotion ITEM_MOTIONS[] = {
        {0, 1, 1, 1},                                                            /* still */
        {1, 1, 1, 1},                                                            /* still */
        {2, 4, 4, 2}, {6, 2, 2, 1}, {8, 8, 8, 1}, {16, 5, 5, 1}, {21, 1, 64, 1}, /* one a tick */
};

/* the motion a status belongs to; nullptr for a number that is none */
constexpr const ItemMotion *item_motion(int status)
{
    for (const ItemMotion &m : ITEM_MOTIONS) {
        if (status >= m.first && status < m.first + m.statuses) {
            return &m;
        }
    }
    return nullptr;
}

#endif
