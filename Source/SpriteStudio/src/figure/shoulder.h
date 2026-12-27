/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What a raised arm does to its shoulder. */
#ifndef FIGURES_SHOULDER_H
#define FIGURES_SHOULDER_H

#include "figure/figure.h"
#include "figure/skeleton.h"

/* does an arm raised like this go out of its shoulder piece upwards? */
bool leaves_piece(const PlacedBone &arm, const PlacedBone &torso);

/* A shoulder's muscle, flesh that begins above the joint, makes the shoulder round. Behind an arm that goes to the front
   it is seen too; under one raised to the side it would come out at the armpit, so it goes into the arm, in the end as
   far below the joint as it was above. */
Part with_muscle(Part flesh, const PlacedBone &arm, const PlacedBone &torso);

/* Where the pieces on a shoulder are. They go with the arm to the side only: when it goes forward or up before him, it
   comes out from under them, and they stay on his trunk. Turned forward, their upper end would come out behind him,
   through his cape. */
PlacedBone on_shoulder(const PlacedBone &arm, const PlacedBone &torso);

#endif
