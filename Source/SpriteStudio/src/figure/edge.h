/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A pose says where a weapon points, not which way its blade faces around its shaft. */
#ifndef FIGURES_EDGE_H
#define FIGURES_EDGE_H

#include "figure/figure.h"
#include "figure/skeleton.h"

/* Turns a weapon that has an edge around itself, so that the edge faces whoever is before him: forwards when he holds it
   up or to the side, downwards when it points at them, as it comes down on them in a blow. It goes on pointing where it
   does. Without this it would turn with his forearm, away from them in the middle of a blow. `seen` is as as_seen()
   leaves it. */
void turn_edges(Skeleton &skeleton, const Figure &seen);

#endif
