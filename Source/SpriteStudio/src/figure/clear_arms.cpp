/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/clear_arms.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "figure/extent.h"
#include "figure/surface.h"

namespace {

constexpr double TOUCHES = 0.3;          /* pixels an arm may be in the body: less than is seen */
constexpr double STEP = 10;              /* percent from one place on the arm that is looked at to the next */
constexpr double ABOVE_ELBOW = 40;       /* percent of the upper arm that is looked at too */
constexpr double MOST = 70, DEGREES = 1; /* how far an arm is turned at most, and in what steps */
constexpr int WAYS = 12;                 /* it may turn */
constexpr double IN_FRONT = 0.9;         /* so much of the body's width counts as its front */
constexpr Bone ARM[] = {Bone::UpperArm, Bone::Forearm, Bone::Hand, Bone::Weapon};

/* how square a cross-section is, as the power its outline goes by: 2 is an ellipse (around_ring in surface.cpp) */
double outline_power(const Part &p)
{
    return 2 / (1 - 0.85 * p.square / 100);
}

/* How far a part of the body reaches to the front, there where the point `at` is in front of it: the pixels from the
   point to its surface, over 0 if the point is inside. */
std::optional<double> behind_surface(const Part &p, const PlacedBone &bone, const Vec3 &at)
{
    const Vec3 d = at - bone.from;
    const double up = dot(d, bone.along) / bone.length * 100, front = dot(d, bone.front) - p.shift_front;
    const double aside = std::abs(dot(d, bone.out) - p.shift_out);

    if (up < p.rings.front().at || up > p.rings.back().at) {
        return std::nullopt;
    }
    const Ring r = outline_at(p.rings, up);

    if (front <= -p.shift_front || aside >= r.wide * IN_FRONT) { /* he holds the arm beside him or behind him */
        return std::nullopt;
    }
    const double power = outline_power(p);

    return r.fore * std::pow(1 - std::pow(aside / r.wide, power), 1 / power) - front;
}

/* a place on an arm that is looked at, and how much of its thickness has to be out of the body */
struct Spot {
    Bone bone;
    double at, thick;
};

std::vector<Spot> spots(const Figure &seen, Side side)
{
    std::vector<Spot> out;
    const auto add = [&](Bone bone, double at, double share) {
        if (const std::optional<Extent> e = extent_at(seen, bone, side, at)) {
            out.push_back({bone, at, e->thick() * share});
        }
    };

    for (double up = ABOVE_ELBOW; up > 0; up -= STEP) {
        add(Bone::UpperArm, 100 - up, 1 - up / ABOVE_ELBOW);
    }
    for (double at = 0; at <= 100; at += STEP) {
        add(Bone::Forearm, at, 1);
        add(Bone::Hand, at, 1);
    }
    return out;
}

double deepest(const Figure &seen, const Skeleton &skeleton, Side side, const std::vector<Spot> &arm)
{
    double most = 0;

    for (const Part &p : seen.parts) {
        if ((p.bone != Bone::Torso && p.bone != Bone::Hips) || p.hang != Hang::No || p.worn_at == Place::Back ||
            p.worn_at == Place::Tail) { /* his arms do not lie against what is behind him */
            continue;
        }
        for (const Side s : {Side::Right, Side::Left}) {
            if (p.side != s && p.side != Side::Both && (p.side != Side::Middle || s != Side::Right)) {
                continue;
            }
            for (const Spot &spot : arm) {
                if (const auto in = behind_surface(p, skeleton.bone(p.bone, s),
                                                   skeleton.bone(spot.bone, side).point(spot.at))) {
                    most = std::max(most, *in + spot.thick);
                }
            }
        }
    }
    return most;
}

/* the arm turned at its shoulder; the weapon stays in the hand and goes on pointing where the pose has it point */
void turn_arm(Skeleton &skeleton, Side side, const Vec3 &axis, double degrees)
{
    const Vec3 shoulder = skeleton.bone(Bone::UpperArm, side).from;

    for (const Bone b : ARM) {
        PlacedBone &bone = skeleton.bones[(int)b][side == Side::Left ? 1 : 0];

        bone.from = shoulder + turned(bone.from - shoulder, axis, degrees);
        if (b == Bone::Weapon) {
            continue;
        }
        bone.along = turned(bone.along, axis, degrees);
        bone.front = turned(bone.front, axis, degrees);
        bone.out = turned(bone.out, axis, degrees);
    }
}

} // namespace

double arm_in_body(const Figure &seen, const Skeleton &skeleton, Side side)
{
    return deepest(seen, skeleton, side, spots(seen, side));
}

void clear_arms(Skeleton &skeleton, const Figure &seen)
{
    for (const Side side : {Side::Right, Side::Left}) {
        const std::vector<Spot> arm = spots(seen, side);
        double least = deepest(seen, skeleton, side, arm);

        if (least <= TOUCHES) {
            continue;
        }
        /* any axis across the trunk or along it: up, forwards, to either side */
        const PlacedBone &torso = skeleton.bone(Bone::Torso, side);
        const Skeleton before = skeleton;

        for (double degrees = DEGREES; degrees <= MOST && least > TOUCHES; degrees += DEGREES) {
            for (int way = 0; way < WAYS; way++) {
                const double round = 360.0 * way / WAYS;
                const Vec3 axis = before.bone(Bone::Torso, side).out * std::cos(radians(round)) +
                                  torso.along * std::sin(radians(round));
                Skeleton tried = before;

                turn_arm(tried, side, axis, degrees);
                if (const double in = deepest(seen, tried, side, arm); in < least) {
                    least = in;
                    skeleton = tried;
                }
            }
        }
    }
}
