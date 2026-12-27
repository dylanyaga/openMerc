/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Arms go around him, not through him. */
#ifndef FIGURES_CLEAR_ARMS_H
#define FIGURES_CLEAR_ARMS_H

#include "figure/figure.h"
#include "figure/skeleton.h"

/* How many pixels too deep an arm is in him: in his trunk, his head or a leg, or in what he wears there. 0 if it is
   outside or only lies on him. An arm before his chest is to be clear of him, one beside him may sink in a little. What
   is behind him does not count, nor what gives way: the points of a skirt, hair, a beard. `seen` is as as_seen() leaves
   it. */
double arm_in_body(const Figure &seen, const Skeleton &skeleton, Side side);

/* The poses are made for a slim body: on a stout one, in a wide robe or beside a hat an arm would go through him. Each
   arm that does is turned at the shoulder, with what it holds, as little as it takes. */
void clear_arms(Skeleton &skeleton, const Figure &seen);

#endif
