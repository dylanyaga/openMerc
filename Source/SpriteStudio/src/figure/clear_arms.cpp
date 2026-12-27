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
#include <vector>

#include "figure/extent.h"
#include "figure/surface.h"

namespace {

constexpr double TOUCHES = 0.3;          /* pixels an arm may be in him: less than is seen */
constexpr double LIES = 0.3;             /* of how thick it is: so far an arm beside him may be in him too */
constexpr double STEP = 10;              /* percent from one place on the arm that is looked at to the next */
constexpr double ABOVE_ELBOW = 40;       /* percent of the upper arm that is kept out of the trunk too */
constexpr double MOST = 70, DEGREES = 1; /* how far an arm is turned at most, and in what steps */
constexpr double GAINS = 0.05;           /* pixels a degree: to turn it farther for less is not worth it */
constexpr int HELD_PLACES = 8;           /* that are looked at on each part of what he holds */
constexpr int WAYS = 12;                 /* it may turn */
constexpr Bone ARM[] = {Bone::UpperArm, Bone::Forearm, Bone::Hand, Bone::Weapon};

/* a part of him that an arm goes around */
struct Solid {
    const Part *part;
    PlacedBone bone;
    bool trunk;  /* or what hangs around his hips: his shoulders are joined to it */
    double over; /* pixels: so thick is the cloth that hangs over it */
};

/* What is behind him his arms do not lie against; the points of a skirt, hair and a beard give way. */
bool in_the_way(const Part &p)
{
    switch (p.bone) {
    case Bone::Torso:
    case Bone::Hips:
        return p.hang != Hang::Flap && p.worn_at != Place::Back && p.worn_at != Place::Tail;
    case Bone::Head:
        return p.worn_at != Place::Beard && p.worn_at != Place::Hair;
    case Bone::Thigh:
        return true;
    default:
        return false;
    }
}

/* does a robe or a skirt go down over this thigh? */
bool under_cloth(const Figure &seen, const PlacedBone &hips, const PlacedBone &thigh)
{
    return std::ranges::any_of(seen.parts, [&](const Part &p) {
        return p.hang == Hang::Closed &&
               dot(thigh.point(50) - hips.from, hips.along) > hips.length * p.rings.front().at / 100;
    });
}

std::vector<Solid> solids(const Figure &seen, const Skeleton &skeleton)
{
    std::vector<Solid> out;

    for (const Part &p : seen.parts) {
        for (const Side s : {Side::Right, Side::Left}) {
            if (!in_the_way(p) ||
                (p.side != s && p.side != Side::Both && (p.side != Side::Middle || s != Side::Right))) {
                continue;
            }
            const PlacedBone &bone = skeleton.bone(p.bone, s);
            const bool covered = p.bone == Bone::Thigh && under_cloth(seen, skeleton.bone(Bone::Hips, s), bone);

            out.push_back({&p, bone, p.bone == Bone::Torso || p.bone == Bone::Hips, covered ? CLOTH_THICK : 0});
        }
    }
    return out;
}

/* a place on an arm that is looked at, how far the arm reaches from its bone there and how much of that has to be out of
   the trunk */
struct Spot {
    Bone bone;
    double at;
    Extent reach;
    double share;
};

/* how thick the arm is from its bone towards there */
double thick_towards(const Spot &spot, const PlacedBone &bone, const Vec3 &way)
{
    const double front = dot(way, bone.front), out = dot(way, bone.out);

    return std::hypot(front * (front > 0 ? spot.reach.front : spot.reach.back),
                      out * (out > 0 ? spot.reach.out : spot.reach.in));
}

/* how many pixels too deep the arm is there */
double too_deep(const Solid &s, const Spot &spot, const PlacedBone &arm)
{
    const Part &p = *s.part;
    const double share = s.trunk ? spot.share : 1;
    const Vec3 at = arm.point(spot.at), d = at - s.bone.from;
    const double up = dot(d, s.bone.along) / s.bone.length * 100;

    if (share <= 0 || up < p.rings.front().at || up > p.rings.back().at) {
        return 0;
    }
    const Ring r = outline_at(p.rings, up);
    const double front = dot(d, s.bone.front) - p.shift_front, out = dot(d, s.bone.out) - p.shift_out;
    const double fore = front > 0 ? r.fore : r.back, far = std::hypot(front, out);

    if (fore <= 0 || r.wide <= 0) {
        return 0;
    }
    if (far < 0.01) {
        return std::min(fore, r.wide);
    }
    const double power = outline_power(p.square), ahead = front / fore;
    const double of_it = std::pow(std::pow(std::abs(ahead), power) + std::pow(std::abs(out) / r.wide, power),
                                  1 / power); /* of the way to its outside */
    const double thick = share * thick_towards(spot, arm, (s.bone.front * front + s.bone.out * out) * (-1 / far));
    /* before him it is seen how deep the arm is in him; beside him it lies on him */
    const double faces = std::max(0.0, ahead / of_it);

    return far / of_it - far + s.over + thick - TOUCHES - LIES * thick * (1 - faces);
}

std::vector<Spot> spots(const Figure &seen, Side side)
{
    std::vector<Spot> out;
    const auto add = [&](Bone bone, double at, double share) {
        if (const std::optional<Extent> e = extent_at(seen, bone, side, at)) {
            out.push_back({bone, at, *e, share});
        }
    };

    for (double at = 0; at <= 100; at += STEP) {
        add(Bone::UpperArm, at, std::max(0.0, 1 - (100 - at) / ABOVE_ELBOW));
        add(Bone::Forearm, at, 1);
        add(Bone::Hand, at, 1);
    }
    return out;
}

/* the same of what he holds in this hand */
std::vector<Spot> spots_held(const Figure &seen, Side side)
{
    std::vector<Spot> out;

    for (const Part &p : seen.parts) {
        if (p.bone != Bone::Weapon || (p.side != side && p.side != Side::Both)) {
            continue;
        }
        const double low = p.rings.front().at, high = p.rings.back().at;

        for (int i = 0; i <= HELD_PLACES; i++) {
            const Ring r = outline_at(p.rings, low + (high - low) * i / HELD_PLACES);

            out.push_back({p.bone,
                           r.at,
                           {r.fore + p.shift_front, r.back - p.shift_front, r.wide + p.shift_out, r.wide - p.shift_out},
                           1});
        }
    }
    return out;
}

/* the most of all these places; if it is `enough` or more, it does not matter how much */
double deepest(const std::vector<Solid> &around, const Skeleton &skeleton, Side side, const std::vector<Spot> &arm,
               double enough = 1000)
{
    double most = 0;

    for (const Spot &spot : arm) {
        for (const Solid &s : around) {
            most = std::max(most, too_deep(s, spot, skeleton.bone(spot.bone, side)));
        }
        if (most >= enough) {
            break;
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
    return deepest(solids(seen, skeleton), skeleton, side, spots(seen, side));
}

void clear_arms(Skeleton &skeleton, const Figure &seen)
{
    const std::vector<Solid> around = solids(seen, skeleton);

    for (const Side side : {Side::Right, Side::Left}) {
        const std::vector<Spot> arm = spots(seen, side);
        /* what he holds may be as deep in him as the pose has it, not deeper */
        const std::vector<Spot> held = spots_held(seen, side);
        const double held_in = deepest(around, skeleton, side, held);
        double least = deepest(around, skeleton, side, arm), turned_by = 0;
        const Skeleton before = skeleton;
        /* whichever way the hand goes from where it is */
        const Vec3 reach = unit(before.bone(Bone::Hand, side).point(100) - before.bone(Bone::UpperArm, side).from);
        const Vec3 one = unit(cross(reach, std::abs(reach.z) < 0.7 ? Vec3{0, 0, 1} : Vec3{1, 0, 0}));
        const Vec3 other = cross(reach, one);

        for (double degrees = DEGREES; degrees <= MOST && least > 0; degrees += DEGREES) {
            for (int way = 0; way < WAYS; way++) {
                const double round = 360.0 * way / WAYS;
                const Vec3 axis = one * std::cos(radians(round)) + other * std::sin(radians(round));
                Skeleton tried = before;

                turn_arm(tried, side, axis, degrees);
                const double wanted = least - (degrees - turned_by) * GAINS;
                const double in = deepest(around, tried, side, arm, wanted);

                if (in < wanted && deepest(around, tried, side, held) <= held_in) {
                    least = in;
                    turned_by = degrees;
                    skeleton = tried;
                }
            }
        }
    }
}
