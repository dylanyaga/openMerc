/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Where the bones of a body are in a pose. */
#ifndef FIGURES_SKELETON_H
#define FIGURES_SKELETON_H

#include "figure/figure.h"
#include "figure/pose.h"
#include "figure/vec.h"

struct PlacedBone {
    Vec3 from;              /* where it begins */
    Vec3 along, front, out; /* at right angles to each other; `out` is away from the middle of him */
    double length = 0;

    /* `at` percent along it */
    Vec3 point(double at) const
    {
        return from + along * (length * at / 100);
    }
};

struct Skeleton {
    PlacedBone bones[BONES][2]; /* his right one, his left one; the same place twice for a bone he has one of */

    const PlacedBone &bone(Bone b, Side s) const
    {
        return bones[(int)b][s == Side::Left ? 1 : 0];
    }
    PlacedBone &bone(Bone b, Side s)
    {
        return bones[(int)b][s == Side::Left ? 1 : 0];
    }
};

/* the middle of the tile he stands on is 0, 0, 0 */
Skeleton place_bones(const Body &body, const Pose &pose);
/* a spider's pose moves it by `forward`, `rise` and the swings and lifts of its legs */
Skeleton place_spider(const SpiderBody &body, const Pose &pose);

#endif
