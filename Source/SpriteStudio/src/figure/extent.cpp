/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/extent.h"

#include <cmath>

#include "figure/surface.h"

namespace {

/* of this part, if it is on the bone of this side and is there at this place */
std::optional<Extent> extent_of(const Part &p, Bone bone, Side side, double at)
{
    const bool here = p.bone == bone && (!is_paired(bone) || is_on(p, side));

    if (!here || p.hang != Hang::No || at < p.rings.front().at || at > p.rings.back().at) {
        return {};
    }
    const Ring r = outline_at(p.rings, at);
    const double out = r.wide + p.shift_out, in = r.wide - p.shift_out;

    return Extent{r.fore + p.shift_front, r.back - p.shift_front, out, is_paired(bone) ? in : out};
}

} // namespace

double share_of_way(const Ring &ring, double square, double front, double out)
{
    const double power = outline_power(square);

    return std::pow(std::pow(std::abs(front) / ring.towards(front), power) + std::pow(std::abs(out) / ring.wide, power),
                    1 / power);
}

std::optional<Extent> extent_at(const Figure &seen, Bone bone, Side side, double at)
{
    std::optional<Extent> all;

    for (const Part &p : seen.parts) {
        if (const std::optional<Extent> e = extent_of(p, bone, side, at)) {
            all = !all ? *e
                       : Extent{std::max(all->front, e->front), std::max(all->back, e->back),
                                std::max(all->out, e->out), std::max(all->in, e->in)};
        }
    }
    return all;
}

std::optional<Extent> largest_at(const Figure &seen, Bone bone, Side side, double at)
{
    std::optional<Extent> largest;

    for (const Part &p : seen.parts) {
        const std::optional<Extent> e = extent_of(p, bone, side, at);

        if (e && (!largest || e->area() > largest->area())) {
            largest = e;
        }
    }
    return largest;
}
