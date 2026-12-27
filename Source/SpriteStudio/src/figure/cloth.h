/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Cloth that hangs: what is under it pushes it out, and from there it falls straight. */
#ifndef FIGURES_CLOTH_H
#define FIGURES_CLOTH_H

#include <vector>

#include "figure/figure.h"
#include "figure/over_arms.h"
#include "figure/skeleton.h"
#include "figure/skin.h"
#include "figure/waist.h"

/* the lines along a skin, from one cross-section to the next */
void lines_along(Lines &out, const Skin &skin);

/* the same as what pushes the cloth that hangs over the skin: the lower end of each line first */
void hangs_over(Lines &under, const Skin &skin);

/* a flap: what it hangs over pushes all of its width to the side of him it is on */
Skin flap_of(const Part &part, const PlacedBone &hips, const Lines &under, const Mesh &mesh);

/* a robe or a cloak: what it hangs over pushes it out; below the hips it trails back, in degrees */
Skin cloth_of(const Part &part, const PlacedBone &hips, const Lines &under, double trail, const Mesh &mesh);

/* all of a cloak, as one cloth, over his hips and behind his arms; `lower` is the skin of its lower half */
void lay_on_him(Cloak &cloak, Skin &lower, const std::vector<Lines> &arms, const PlacedBone &hips,
                const PlacedBone &torso);

#endif
