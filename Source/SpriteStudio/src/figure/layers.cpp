/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/layers.h"

#include <algorithm>
#include <cmath>

#include "figure/extent.h"
#include "figure/surface.h"

namespace {

constexpr double PRESSED = 0.3;     /* pixels: so far inside the next layer */
constexpr double JUST_BEYOND = 3.5; /* pixels */
constexpr double ON_EDGE = 0.01;    /* percent: what is on the seam of a cloak's halves is under it */
constexpr double AT_JOINT = 5;      /* percent of the bone: what ends so near its end goes up to the joint */

/* a robe's own belt, over the trunk that has the robe's colour; the bones of a rotting arm are in its flesh, not over it */
bool trims(const Part &outer, const Part &inner)
{
    return layer_of(outer) > layer_of(Place::Body) && inner.worn_at == Place::Body && outer.worn_at != Place::Body &&
           inner.cloth_of == outer.cloth_of && inner.material != outer.material;
}

bool on_trunk(Bone b)
{
    return b == Bone::Hips || b == Bone::Torso || b == Bone::Neck;
}

} // namespace

int layer_of(Place worn_at)
{
    switch (worn_at) {
    case Place::Hair:
    case Place::Beard:
    case Place::Tail:
    case Place::Hat:
    case Place::Weapon:
        return 0;
    case Place::Legs:
        return 2;
    case Place::Top:
    case Place::Feet:
    case Place::Arms:
        return 3;
    case Place::Over:
        return 4;
    case Place::Shoulders:
        return 5;
    case Place::Back:
        return 6;
    default:
        return 1;
    }
}

int layer_of(const Part &part)
{
    return layer_of(part.cloth_of);
}

bool covers(const Part &outer, Side outer_side, const Part &inner, Side inner_side)
{
    const bool same = outer.bone == inner.bone && (!is_paired(outer.bone) || outer_side == inner_side);

    return !outer.plate && outer.hang != Hang::Flap && layer_of(inner) > 0 &&
           (layer_of(outer) > layer_of(inner) || trims(outer, inner)) &&
           (same || (on_trunk(outer.bone) && on_trunk(inner.bone)));
}

double pressed_by(const Part &outer, const Part &inner)
{
    return PRESSED * std::max(1, layer_of(outer) - layer_of(inner));
}

Vec3 pressed_in(const Vec3 &at, const PlacedBone &bone, const Part &outer, const Ring &ring, double by)
{
    const Vec3 middle = bone.point(ring.at) + bone.front * outer.shift_front + bone.out * outer.shift_out;
    const Vec3 d = at - middle;
    const double front = dot(d, bone.front), out = dot(d, bone.out), far = std::hypot(front, out);
    const double fore = front > 0 ? ring.fore : ring.back;

    if (far <= 0 || (outer.worn_at == Place::Back && front > 0)) {
        return at;
    }
    if (fore <= 0 || ring.wide <= 0) {
        return at;
    }
    const double power = outline_power(outer.square);
    const double share = std::pow(std::pow(std::abs(front) / fore, power) + std::pow(std::abs(out) / ring.wide, power),
                                  1 / power); /* of the way to the part's outside */
    const double most = std::max(0.0, far / share - by);

    return far <= most ? at : at + (bone.front * front + bone.out * out) * (most / far - 1);
}

void press_in(std::vector<Vec3> &corners, const Part &outer, const PlacedBone &bone, double by)
{
    const double first = outer.rings.front().at, last = outer.rings.back().at, beyond = JUST_BEYOND / bone.length * 100;
    const auto up = [&bone](const Vec3 &at) {
        return dot(at - bone.from, bone.along) / bone.length * 100;
    };
    double low = first, high = last; /* where they end */

    if (is_paired(outer.bone)) {
        for (const Vec3 &c : corners) {
            low = std::min(low, up(c));
            high = std::max(high, up(c));
        }
    }
    const bool in_below = first <= AT_JOINT && low < first && low >= first - beyond,
               in_above = last >= 100 - AT_JOINT && high > last && high <= last + beyond;
    const double inside = by / bone.length * 100;

    for (Vec3 &c : corners) {
        const double here = up(c);
        const bool under = here < first - ON_EDGE;
        const bool over = here > last + ON_EDGE;

        if ((under && !in_below) || (over && !in_above)) {
            continue;
        }
        const double there = under ? first + inside : over ? last - inside : here;

        c += bone.along * ((there - here) / 100 * bone.length);
        c = pressed_in(c, bone, outer, outline_at(outer.rings, there), by);
    }
}
