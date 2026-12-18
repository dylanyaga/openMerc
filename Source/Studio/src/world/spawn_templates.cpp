/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/spawn_templates.h"

#include <algorithm>

namespace {

/* the template number for the rank spawn_penta_enemy rolls (the rank runs 0 up) */
int template_for_rank(int rank)
{
    if (rank >= 22) {
        return CT_PENTATOP1ST + std::min(rank - 22, 3);
    }
    if (rank > 17) {
        return CT_PENTAICE1ST + std::min(rank - 17, 4);
    }
    return CT_PENTA1ST + rank;
}

} // namespace

std::vector<int> penta_enemies(int level)
{
    std::vector<int> ranks;

    switch (level) {
    case 10:
        ranks = {9, 10};
        break;
    case 11:
        ranks = {11, 12};
        break;
    case 17:
        ranks = {17, 18};
        break;
    case 18:
        ranks = {18, 19};
        break;
    case 21:
        ranks = {22};
        break;
    case 22:
        ranks = {23};
        break;
    case 23:
        ranks = {24};
        break;
    default:
        ranks = {level - 1, level, level + 1};
        break;
    }
    std::vector<int> out;

    for (int r : ranks) {
        const int t = template_for_rank(std::max(r, 0));

        if (std::find(out.begin(), out.end(), t) == out.end()) {
            out.push_back(t);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

int penta_bonus(int number)
{
    return (number * number * 3) / 7 + 1;
}
