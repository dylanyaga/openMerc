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
 * How experience is scaled between characters of different rank (the ranks
 * themselves are in Common/ranks.h).
 *
 * For one character: Character::rank(), rank_diff(), in_attack_range(),
 * in_group_range(), scale_exp() (core/entity/character.h).
 */
#ifndef OPENMERC_RANKS_H
#define OPENMERC_RANKS_H

#include "Common/ranks.h"

namespace Ranks {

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
