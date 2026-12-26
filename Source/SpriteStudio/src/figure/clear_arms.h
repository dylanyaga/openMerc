/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Arms in front of him stay in front of him. */
#ifndef FIGURES_CLEAR_ARMS_H
#define FIGURES_CLEAR_ARMS_H

#include "figure/figure.h"
#include "figure/skeleton.h"

/* How many pixels of an arm that is in front of him are in his chest or belly, or in what he wears there; 0 if none.
   From above the elbow to the fingers; near the shoulder an arm may lie against the chest. `seen` is as as_seen()
   leaves it. */
double arm_in_body(const Figure &seen, const Skeleton &skeleton, Side side);

/* The poses are made for a slim body: on a stout one, or in a thick coat, an arm that crosses in front would go through
   him. Each arm that does is turned at the shoulder, with what it holds, as little as it takes. */
void clear_arms(Skeleton &skeleton, const Figure &seen);

#endif
