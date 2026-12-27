/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Cloth that crosses the waist. A cloak is two parts: one leans with the torso, one hangs from the hips. When he bends
   they open like a book, and the cloth between them goes around the hips in an arc. */
#ifndef FIGURES_WAIST_H
#define FIGURES_WAIST_H

#include <vector>

#include "figure/figure.h"
#include "figure/skeleton.h"
#include "figure/skin.h"

/* a cloak of two halves, which end at the waist, and the cloth between them */
struct Cloak {
    const Part *below, *above;
    Skin hinge, upper; /* `upper`: of the half above, once he is dressed */
};

/* A robe that covers his trunk too goes on from the hips to there, around his seat, when he bends. */
struct Robe {
    const Part *below;
    Part whole; /* as it was: by its length go the holes of one in tatters */
    Part above; /* its upper end, as it is on the trunk */
    Skin hinge;
};

/* All of them among these parts, which are cut at the waist there. They point to the parts. */
std::vector<Cloak> cut_cloaks(std::vector<Part> &parts, const PlacedBone &hips, const PlacedBone &torso);
std::vector<Robe> cut_robes(std::vector<Part> &parts, const PlacedBone &hips, const PlacedBone &torso);

/* the bone `share` of the way from one to the other, which begin at the same place */
PlacedBone bone_between(const PlacedBone &a, const PlacedBone &b, double share);

/* presses corners in, `by` pixels under the arc of cloth between two halves: the hips' bone and the torso's leave a wedge
   there */
void press_under_arc(Corners &corners, const Part &below, const Part &above, const PlacedBone &hips,
                     const PlacedBone &torso, double by);

#endif
