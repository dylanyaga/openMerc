/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/shoulder.h"

#include <algorithm>
#include <cmath>

#include "figure/outline.h"

namespace {

/* Where a shoulder piece is when the arm is raised to the side: a shoulder tilts with it only so far, then it rises and
   moves in. Turned with the arm all the way, a piece would come out below, at the armpit. */
constexpr double SHOULDER_TILTS = 40;                /* degrees from hanging down */
constexpr double SHOULDER_IN = 2.5, SHOULDER_UP = 1; /* pixels, once the arm is level */

/* degrees from hanging down */
double raised_by(const PlacedBone &arm, const PlacedBone &torso)
{
    return degrees(std::acos(std::clamp(-dot(arm.along, torso.along), -1.0, 1.0)));
}

/* 0 as long as the shoulder tilts with the arm, 1 once the arm is level */
double lifted_by(double raised)
{
    return std::clamp((raised - SHOULDER_TILTS) / (90 - SHOULDER_TILTS), 0.0, 1.0);
}

/* 1 for an arm that goes twice as far to the side as to the front or the back, 0 for one that goes as far there */
double aside_by(const PlacedBone &arm, const PlacedBone &torso)
{
    const double out = dot(arm.along, torso.out), ahead = std::abs(dot(arm.along, torso.front));

    return out > ahead ? std::min(1.0, 2 * (1 - ahead / out)) : 0;
}

} // namespace

bool leaves_piece(const PlacedBone &arm, const PlacedBone &torso)
{
    return raised_by(arm, torso) > SHOULDER_TILTS;
}

Part with_muscle(Part flesh, const PlacedBone &arm, const PlacedBone &torso)
{
    const double lifted = lifted_by(raised_by(arm, torso)) * aside_by(arm, torso);
    const Ring top = flesh.rings.front();

    if (top.at < 0 && lifted > 0) {
        const Ring now = outline_at(flesh.rings, top.at * (1 - 2 * lifted));

        std::erase_if(flesh.rings, [&now](const Ring &r) { return r.at <= now.at; });
        flesh.rings.insert(flesh.rings.begin(), now);
        flesh.shift_out *= 1 - lifted;
    }
    return flesh;
}

PlacedBone on_shoulder(const PlacedBone &arm, const PlacedBone &torso)
{
    const double raised = raised_by(arm, torso), aside = aside_by(arm, torso), lifted = lifted_by(raised) * aside;
    const Vec3 down = torso.along * -1, forward = cross(down, torso.out);
    PlacedBone piece = arm;

    piece.along = down;
    piece.front = torso.front;
    piece.out = torso.out;
    for (Vec3 *v : {&piece.along, &piece.out}) {
        *v = turned(*v, forward, std::min(raised * aside, SHOULDER_TILTS));
    }
    piece.from += torso.out * (-SHOULDER_IN * lifted) + torso.along * (SHOULDER_UP * lifted);
    return piece;
}
