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
 * Ranks: the 24 military ranks (RANKS, data.h; names in rank_name[])
 * that a character's total experience (points_tot) earns, and how
 * experience is scaled between characters of different rank.
 *
 * For one character: Character::rank(), rank_diff(), in_attack_range(),
 * in_group_range(), scale_exp() (core/entity/character.h).
 */
#ifndef OPENMERC_RANKS_H
#define OPENMERC_RANKS_H

#include "core/gendefs.h"
#include "core/data.h"

namespace Ranks {

/* the points each rank starts at: rank r+1 from start[r] on (rank 0
   below 50); RANKS-1 (23) is the highest */
inline constexpr int start[RANKS - 1] = {50,       850,      4900,     17700,    48950,    113750,   233800,  438600,
                                         766650,   1266650,  1998700,  3035500,  4463550,  6384350,  8915600, 12192400,
                                         16368450, 21617250, 28133300, 36133300, 49014500, 63000600, 80977100};

/* the rank <points> earn (was points2rank) */
constexpr int rank_of(int points)
{
    for (int r = 0; r < RANKS - 1; r++) {
        if (points < start[r]) {
            return r;
        }
    }
    return RANKS - 1;
}

/* experience until the next rank (the smallest number of points that
   reaches it); 0 at the highest rank (was points_tolevel). (The original
   searched for it with a binary search that was off by up to 2 and gave 0
   at 0 points.) */
constexpr int to_next(int points)
{
    int r = rank_of(points);

    if (r >= RANKS - 1) {
        return 0;
    }
    return start[r] - points;
}

/* the factor for experience earned from someone <diff> ranks above
   (negative: below), from diff -24 to +24 */
inline constexpr float exp_scale_tab[49] = {
        //       -24, -23, -22, -21, -20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10,  -9,  -8,  -7,  -6,  -5,  -4,  -3,  -2,  -1,   0,
        0.01, 0.01, 0.01, 0.01, 0.01, 0.01, 0.01, 0.01, 0.01, 0.02, 0.03, 0.04, 0.05, 0.06, 0.07, 0.10, 0.15, 0.20,
        0.25, 0.33, 0.50, 0.70, 0.80, 0.90, 1.00,

        //         1,   2,   3,   4,   5,   6,   7,   8,   9 , 10,  11,  12,  13,  14,  15,  16,  17,  18,  19,  20,  21,  22,  23,  24
        1.02, 1.04, 1.08, 1.16, 1.32, 1.50, 1.75, 2.00, 2.25, 2.50, 2.75, 3.00, 3.25, 3.50, 3.75, 4.00, 4.00, 4.00,
        4.00, 4.00, 4.00, 4.00, 4.00, 4.00};

/* <exp> earned by someone of rank <own> from someone of rank <other>
   (was scale_exps2) */
constexpr int scale_exp(int own, int other, int exp)
{
    int diff;

    diff = other - own;

    diff += 24;
    if (diff < 0) {
        diff = 0;
    }
    if (diff > 48) {
        diff = 48;
    }

    return (int)(exp * exp_scale_tab[diff]);
}

} // namespace Ranks

#endif
