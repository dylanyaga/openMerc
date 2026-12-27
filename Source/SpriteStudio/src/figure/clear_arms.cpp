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
constexpr double HELD_STEP = 1;          /* pixels from one place on what he holds to the next */
constexpr double IN_HAND = 7;            /* pixels of it around the hand: his other hand may be there */
constexpr double MOST_HELD = 60;         /* degrees it is turned in the hand at most */
constexpr int WAYS = 12;                 /* it may turn */
constexpr Bone ARM[] = {Bone::UpperArm, Bone::Forearm, Bone::Hand, Bone::Weapon};

/* a part of him that an arm goes around */
struct Solid {
    const Part *part;
    PlacedBone bone;
    bool trunk;  /* or what hangs around his hips: his shoulders are joined to it */
    bool arm;    /* his hand may hold what goes around it */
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

/* What he holds in this hand goes around his legs and his arms too, but for the one that holds it. */
bool in_its_way(const Part &p, Side side, Side hand)
{
    switch (p.bone) {
    case Bone::Shin:
    case Bone::UpperArm:
        return true;
    case Bone::Forearm:
    case Bone::Hand:
        return side != hand;
    default:
        return in_the_way(p);
    }
}

/* does a robe or a skirt go down over this thigh or shin? */
bool under_cloth(const Figure &seen, const PlacedBone &hips, const PlacedBone &leg)
{
    return std::ranges::any_of(seen.parts, [&](const Part &p) {
        return p.hang == Hang::Closed &&
               dot(leg.point(50) - hips.from, hips.along) > hips.length * p.rings.front().at / 100;
    });
}

/* what an arm goes around, or what is in this hand */
std::vector<Solid> solids(const Figure &seen, const Skeleton &skeleton, std::optional<Side> hand = {})
{
    std::vector<Solid> out;

    for (const Part &p : seen.parts) {
        for (const Side s : {Side::Right, Side::Left}) {
            if (!(hand ? in_its_way(p, s, *hand) : in_the_way(p)) ||
                (p.side != s && p.side != Side::Both && (p.side != Side::Middle || s != Side::Right))) {
                continue;
            }
            const PlacedBone &bone = skeleton.bone(p.bone, s);
            const bool leg = p.bone == Bone::Thigh || p.bone == Bone::Shin;
            const bool arm = p.bone == Bone::UpperArm || p.bone == Bone::Forearm || p.bone == Bone::Hand;
            const bool covered = leg && under_cloth(seen, skeleton.bone(Bone::Hips, s), bone);

            out.push_back({&p, bone, p.bone == Bone::Torso || p.bone == Bone::Hips, arm, covered ? CLOTH_THICK : 0});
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

/* the same of what he holds in this hand; `pixels` is how long its bone is */
std::vector<Spot> spots_held(const Figure &seen, Side side, double pixels)
{
    std::vector<Spot> out;

    for (const Part &p : seen.parts) {
        if (p.bone != Bone::Weapon || (p.side != side && p.side != Side::Both)) {
            continue;
        }
        const double low = p.rings.front().at, high = p.rings.back().at;
        const int places = std::max(1, (int)std::ceil((high - low) / 100 * pixels / HELD_STEP));

        for (int i = 0; i <= places; i++) {
            const Ring r = outline_at(p.rings, low + (high - low) * i / places);

            out.push_back({p.bone,
                           r.at,
                           {r.fore + p.shift_front, r.back - p.shift_front, r.wide + p.shift_out, r.wide - p.shift_out},
                           1});
        }
    }
    return out;
}

/* the most of all these places, and of the ground for what he holds; if it is `enough` or more, it does not matter how
   much */
double deepest(const std::vector<Solid> &around, const Skeleton &skeleton, Side side, const std::vector<Spot> &arm,
               double enough = 1000)
{
    double most = 0;

    for (const Spot &spot : arm) {
        const PlacedBone &bone = skeleton.bone(spot.bone, side);
        const bool held = spot.bone == Bone::Weapon;
        const bool in_hand = held && std::abs(spot.at) / 100 * bone.length < IN_HAND;

        for (const Solid &s : around) {
            if (!in_hand || !s.arm) {
                most = std::max(most, too_deep(s, spot, bone));
            }
        }
        if (held) {
            most = std::max(most, thick_towards(spot, bone, {0, 0, -1}) - bone.point(spot.at).z);
        }
        if (most >= enough) {
            break;
        }
    }
    return most;
}

void turn_bone(PlacedBone &bone, const Vec3 &axis, double degrees)
{
    bone.along = turned(bone.along, axis, degrees);
    bone.front = turned(bone.front, axis, degrees);
    bone.out = turned(bone.out, axis, degrees);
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
        turn_bone(bone, axis, degrees);
    }
}

/* Turns something of his by as little as it takes to have it out of him, away from where it points in whichever direction
   that is. `turn` turns it in a skeleton by so many degrees around an axis; `depth` says how deep it is in him then, or
   anything from `enough` on if it is no less than that. */
template <class Turned, class Depth>
void turn_out(Skeleton &skeleton, const Vec3 &points, double most, const Turned &turn, const Depth &depth)
{
    const Skeleton before = skeleton;
    const Vec3 one = unit(cross(points, std::abs(points.z) < 0.7 ? Vec3{0, 0, 1} : Vec3{1, 0, 0}));
    const Vec3 other = cross(points, one);
    double least = depth(before, 1000.0), turned_by = 0;

    for (double degrees = DEGREES; degrees <= most && least > 0; degrees += DEGREES) {
        for (int way = 0; way < WAYS; way++) {
            const double round = 360.0 * way / WAYS;
            Skeleton tried = before;

            turn(tried, one * std::cos(radians(round)) + other * std::sin(radians(round)), degrees);
            const double wanted = least - (degrees - turned_by) * GAINS;

            if (const double in = depth(tried, wanted); in < wanted) {
                least = in;
                turned_by = degrees;
                skeleton = tried;
            }
        }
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
        /* whichever way the hand goes from where it is */
        const Vec3 reach = unit(skeleton.bone(Bone::Hand, side).point(100) - skeleton.bone(Bone::UpperArm, side).from);

        turn_out(
                skeleton, reach, MOST,
                [side](Skeleton &tried, const Vec3 &axis, double degrees) { turn_arm(tried, side, axis, degrees); },
                [&](const Skeleton &tried, double enough) { return deepest(around, tried, side, arm, enough); });
    }
}

void clear_weapons(Skeleton &skeleton, const Figure &seen)
{
    for (const Side side : {Side::Right, Side::Left}) {
        const PlacedBone weapon = skeleton.bone(Bone::Weapon, side);
        const std::vector<Solid> around = solids(seen, skeleton, side);
        const std::vector<Spot> held = spots_held(seen, side, weapon.length);

        turn_out(
                skeleton, weapon.along, MOST_HELD,
                [side](Skeleton &tried, const Vec3 &axis, double degrees) {
                    turn_bone(tried.bones[(int)Bone::Weapon][side == Side::Left ? 1 : 0], axis, degrees);
                },
                [&](const Skeleton &tried, double enough) { return deepest(around, tried, side, held, enough); });
    }
}
