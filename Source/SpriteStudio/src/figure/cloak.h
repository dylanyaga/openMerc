/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* How a cloak of two halves falls over whoever wears it. */
#ifndef FIGURES_CLOAK_H
#define FIGURES_CLOAK_H

#include <cstddef>
#include <vector>

#include "figure/over_arms.h"

/* The legs may push the lower half out close under the waist, and that would be a shelf, dark from above: here the cloth
   comes down to there at a slant, from the shoulders on. `cloth`: all of the cloak, the lowest first; `waist`: the upper
   end of its lower half. */
void slant_to_hips(const std::vector<ClothRing> &cloth, size_t waist);

/* Its lower edge runs down to a point behind him: each line down the cloth is made longer or shorter. `cloth`: from the
   lower edge up; the corners of each go around evenly, the first in front of him. `inwards`: from its outer side to its
   inner one, where they lie against each other. */
void cut_to_point(const std::vector<ClothRing> &cloth, const Vec3 &inwards);

#endif
