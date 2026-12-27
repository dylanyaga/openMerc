/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/outline.h"

#include <algorithm>
#include <cmath>

namespace {

/* the slope of a smooth line at a point between two stretches with slopes a and b: flat where the line turns */
double slope_between(double a, double b, double len_a, double len_b)
{
    if (a * b <= 0) {
        return 0;
    }
    const double w1 = 2 * len_b + len_a, w2 = len_b + 2 * len_a;

    return (w1 + w2) / (w1 / a + w2 / b);
}

/* one of the widths at `at`, which lies between the rings i and i + 1 */
double smooth(const std::vector<Ring> &r, size_t i, double at, double Ring::*width)
{
    const auto len = [&r](size_t k) {
        return r[k + 1].at - r[k].at;
    };
    const auto slope = [&](size_t k) {
        return (r[k + 1].*width - r[k].*width) / len(k);
    };
    const double here = slope(i), h = len(i), t = (at - r[i].at) / h;
    const double start = i > 0 ? slope_between(slope(i - 1), here, len(i - 1), h) : here;
    const double end = i + 2 < r.size() ? slope_between(here, slope(i + 1), h, len(i + 1)) : here;
    const double t2 = t * t, t3 = t2 * t;

    return (2 * t3 - 3 * t2 + 1) * r[i].*width + (t3 - 2 * t2 + t) * h * start + (3 * t2 - 2 * t3) * r[i + 1].*width +
           (t3 - t2) * h * end;
}

} // namespace

Ring outline_at(const std::vector<Ring> &rings, double at)
{
    at = std::clamp(at, rings.front().at, rings.back().at);
    size_t i = 0;

    while (i + 2 < rings.size() && at >= rings[i + 1].at) {
        i++;
    }
    return {at, smooth(rings, i, at, &Ring::wide), smooth(rings, i, at, &Ring::fore),
            smooth(rings, i, at, &Ring::back)};
}

std::optional<Ring> whole_outline_at(const Part &part, double at, double length)
{
    const Ring &low = part.rings.front(), &high = part.rings.back();
    const bool above = at > high.at;
    const double beyond = std::max(low.at - at, at - high.at) / 100 * length;
    const double end = above ? part.round_end : part.round_start;

    if (beyond <= 0) {
        return outline_at(part.rings, at);
    }
    if (beyond >= end) {
        return std::nullopt;
    }
    Ring r = (above ? high : low).shrunk(std::sqrt(1 - beyond / end * (beyond / end)));

    r.at = at;
    return r;
}

double share_of_way(const Ring &ring, double square, double front, double out)
{
    const double power = outline_power(square);

    return std::pow(std::pow(std::abs(front) / ring.towards(front), power) + std::pow(std::abs(out) / ring.wide, power),
                    1 / power);
}
