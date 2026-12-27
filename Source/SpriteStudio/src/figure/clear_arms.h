/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Arms and what he holds go around him, not through him. */
#ifndef FIGURES_CLEAR_ARMS_H
#define FIGURES_CLEAR_ARMS_H

#include <array>
#include <vector>

#include "figure/figure.h"
#include "figure/pose.h"
#include "figure/skeleton.h"

/* How many pixels too deep an arm is in him: in his trunk, his head or a leg, or in what he wears there. 0 if it is
   outside or only lies on him. An arm before his chest is to be clear of him, one beside him may sink in a little. What
   is behind him does not count, nor what gives way: the points of a skirt, hair, a beard. `seen` is as as_seen() leaves
   it. */
double arm_in_body(const Figure &seen, const Skeleton &skeleton, Side side);

/* how far his right and his left arm are turned at the shoulder: around this axis, as many degrees as it is long */
using ArmTurns = std::array<Vec3, 2>;

/* The poses are made for a slim body: on a stout one, in a wide robe or beside a hat an arm would go through him. Each
   arm that does is turned at the shoulder, as little as it takes from `start` on; what it holds goes on pointing where
   it did. Returns how far they are turned then, all in all. */
ArmTurns clear_arms(Skeleton &skeleton, const Figure &seen, const ArmTurns &start = {});

/* Where clear_arms() is to start in each picture of a motion. By itself one picture may take an arm around him on
   another side than the next, or only one of them has to, and his hand would jump: here each goes along with those
   beside it. `ring`: after the last picture comes the first. */
std::vector<ArmTurns> arms_in_motion(const Figure &seen, const std::vector<Pose> &poses, bool ring);

/* The same for what he holds, once his arms are where they stay: it is turned in the hand, out of his trunk, his head, his
   legs, his arms and the ground. Near the hand his other hand and arm do not count, they may hold it too. */
void clear_weapons(Skeleton &skeleton, const Figure &seen);

/* What he wears on his shoulders: `pieces` is the skeleton with each upper arm where the pieces of that side are. They
   are moved to the side, off his head and what he wears on it, and never far. The pieces of a side go together. */
void clear_shoulders(Skeleton &pieces, const Figure &seen);

#endif
