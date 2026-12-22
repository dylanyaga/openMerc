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
 * The 24 military ranks: their names, and the total experience (points_tot)
 * that earns each. Shared by the server and the client.
 */
#ifndef OPENMERC_COMMON_RANKS_H
#define OPENMERC_COMMON_RANKS_H

inline constexpr int RANKS = 24;

inline constexpr const char *rank_name[RANKS] = {
        "Private",
        "Private First Class",
        "Lance Corporal",
        "Corporal",
        "Sergeant",
        "Staff Sergeant",
        "Master Sergeant",
        "First Sergeant",
        "Sergeant Major",
        "Second Lieutenant",
        "First Lieutenant",
        "Captain",
        "Major",
        "Lieutenant Colonel",
        "Colonel",
        "Brigadier General",
        "Major General",
        "Lieutenant General",
        "General",
        "Field Marshal",
        "Knight of openMerc",
        "Baron of openMerc",
        "Earl of openMerc",
        "Warlord of openMerc",
};

namespace Ranks {

/* the points each rank starts at: rank r+1 from start[r] on (rank 0
   below 50); RANKS-1 (23) is the highest */
inline constexpr int start[RANKS - 1] = {50,       850,      4900,     17700,    48950,    113750,   233800,  438600,
                                         766650,   1266650,  1998700,  3035500,  4463550,  6384350,  8915600, 12192400,
                                         16368450, 21617250, 28133300, 36133300, 49014500, 63000600, 80977100};

/* the rank <points> earn */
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
   reaches it); 0 at the highest rank. (The original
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

} // namespace Ranks

#endif
