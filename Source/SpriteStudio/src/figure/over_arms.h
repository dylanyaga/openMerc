/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A cloak hangs behind his arms: one that swings back takes the cloth with it and does not go through it. */
#ifndef FIGURES_OVER_ARMS_H
#define FIGURES_OVER_ARMS_H

#include <cstddef>
#include <vector>

#include "figure/vec.h"

/* a cross-section of the cloth, and which way is up, to the front and to the side there */
struct ClothRing {
    Vec3 *corners;
    size_t around;
    Vec3 from, along, front, out;

    Vec3 middle() const
    {
        Vec3 sum;

        for (size_t k = 0; k < around; k++) {
            sum += corners[k];
        }
        return sum * (1 / (double)around);
    }
};

struct Line {
    Vec3 a, b;
};

using Lines = std::vector<Line>;

/* Moves the corners back where an arm has gone behind the cloth; one that hangs beside it only touches its edge. `cloth`:
   all of the cloak, the lowest first; `arms`: for each the lines on its skin and on what is worn on it. Below an arm the
   cloth falls straight. */
void fall_behind(const std::vector<ClothRing> &cloth, const std::vector<Lines> &arms);

#endif
