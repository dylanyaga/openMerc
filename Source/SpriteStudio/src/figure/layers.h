/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What is worn over something covers it. Clothes, plates and bodies have their own measures, so somewhere what is
   underneath would stand out; it is pressed in there, as clothes do. What is seen on the outside keeps its shape. */
#ifndef FIGURES_LAYERS_H
#define FIGURES_LAYERS_H

#include <vector>

#include "figure/skeleton.h"

/* how far out something lies: his body is 1, a cloak the farthest; 0 is neither over nor under anything (hair, a hat,
   what he holds, a tail) */
int layer_of(Place worn_at);

/* the same of a part: what a thing covers of his body lies where the thing does */
int layer_of(const Part &part);

/* does this part cover that one where both are: over it, on the same bone or both on his trunk? Not a plate or a flap, which
   lie on one side only. `side` is which of his two the parts are on. */
bool lies_over(const Part &outer, Side outer_side, const Part &inner, Side inner_side);

/* pixels: so far inside the outer one it is then, the farther the more layers are between them */
double pressed_by(const Part &outer, const Part &inner);

/* the point, or where it is once it lies `by` pixels inside this cross-section of the part; one that only covers his back
   leaves alone what is before its middle */
Vec3 pressed_in(const Vec3 &at, const PlacedBone &bone, const Part &outer, const Ring &ring, double by);

/* the corners of a skin under the part; if the part goes up to a joint, what goes just beyond the joint is pulled in too:
   a hip that turns in the trousers */
void press_in(std::vector<Vec3> &corners, const Part &outer, const PlacedBone &bone, double by);

/* A braid, a ponytail and a long beard are of one piece with the head. Where they hang down on him, before him or
   behind him, their outer side stays outside of his trunk and of what is on it; from there down they fall straight.
   `corners`: `around` to a cross-section, the lowest first. */
void lay_on_trunk(std::vector<Vec3> &corners, size_t around, const Part &hair, const Figure &seen,
                  const Skeleton &skeleton);

#endif
