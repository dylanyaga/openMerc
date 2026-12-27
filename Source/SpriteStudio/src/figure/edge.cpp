/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/edge.h"

#include <algorithm>

namespace {

const Vec3 AHEAD = {1, 0, 0}, UP = {0, 0, 1};
constexpr double BLOW = 0.5; /* how much the way of a blow counts, beside where they stand */

bool has_edge(const Figure &seen, Side side)
{
    return std::ranges::any_of(seen.parts, [side](const Part &p) {
        return p.edge && p.bone == Bone::Weapon && (p.side == side || p.side == Side::Both);
    });
}

/* where the edge of a weapon that points this way should face: at right angles to it */
Vec3 facing(const Vec3 &along)
{
    const Vec3 before = AHEAD - along * dot(AHEAD, along);
    const Vec3 blow = AHEAD * dot(along, UP) - UP * dot(along, AHEAD); /* where its tip goes in a blow from above */

    return before + blow * BLOW;
}

} // namespace

void turn_edges(Skeleton &skeleton, const Figure &seen)
{
    for (const Side side : {Side::Right, Side::Left}) {
        PlacedBone &weapon = skeleton.bones[(int)Bone::Weapon][side == Side::Left ? 1 : 0];
        const Vec3 to = facing(weapon.along);

        if (!has_edge(seen, side) || length(to) < 1e-6) {
            continue;
        }
        const double hand = dot(cross(weapon.along, weapon.front), weapon.out) < 0 ? -1 : 1;

        weapon.front = unit(to);
        weapon.out = cross(weapon.along, weapon.front) * hand;
    }
}
