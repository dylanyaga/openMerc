/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/under_hat.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "figure/surface.h"

namespace {

constexpr double INSIDE = 0.5, STEP = 0.5; /* pixels: how far inside the hat, and from ring to ring */
constexpr double CLOSED = 0.8; /* a hat this deep in front, as a share of its width, is no longer open there */

/* a part's outline at this height, its round ends too; nullopt above and below it */
std::optional<Ring> outline(const Part &p, double at, double length)
{
    const Ring &low = p.rings.front(), &high = p.rings.back();
    const bool above = at > high.at;
    const double beyond = std::max(low.at - at, at - high.at) / 100 * length, end = above ? p.round_end : p.round_start;

    if (beyond <= 0) {
        return outline_at(p.rings, at);
    }
    if (beyond >= end) {
        return std::nullopt;
    }
    const Ring &last = above ? high : low;
    const double share = std::sqrt(1 - beyond / end * (beyond / end));

    return Ring{at, last.wide * share, last.fore * share, last.back * share};
}

/* how far a part in the middle reaches from the bone */
struct Reach {
    double out, front, back;
};

Reach reach(const Part &p, const Ring &r)
{
    return {r.wide, p.shift_front + r.fore, r.back - p.shift_front};
}

/* The hat at a height: the widest of its parts there. A brim's peak or a bear's snout is only on it. */
std::optional<Reach> hat_at(const std::vector<Part> &hat, double at, double length)
{
    std::optional<Reach> widest;

    for (const Part &p : hat) {
        const std::optional<Ring> r = p.side == Side::Middle ? outline(p, at, length) : std::nullopt;

        if (r && (!widest || reach(p, *r).out > widest->out)) {
            widest = reach(p, *r);
        }
    }
    return widest;
}

} // namespace

Part under_hat(const Part &part, const std::vector<Part> &hat, double length)
{
    const double percent = 100 / length; /* a pixel */
    const double low = part.rings.front().at, top = part.rings.back().at + part.round_end * percent;
    const int steps = std::max(1, (int)std::ceil((top - low) / percent / STEP));
    Part out = part;
    bool under = false, closed = false, changed = false; /* there is hat; it is in front of the face; not as it was */

    out.rings.clear();
    out.round_end = 0; /* its rings are part of the others */
    for (int i = 0; i <= steps; i++) {
        const double at = std::lerp(low, top, (double)i / steps);
        const std::optional<Reach> over = hat_at(hat, at, length);
        const Ring r = outline(part, at, length).value_or(Ring{at, 0, 0, 0});

        if (!over && !under) {
            out.rings.push_back(r);
            continue;
        }
        const bool above = !over || (under && !hat_at(hat, at + INSIDE * percent, length));
        const bool first = !under, was_open = !closed;

        under = true;
        closed = closed || (over && over->front >= std::min(reach(part, r).front, over->out * CLOSED));

        /* how wide it may be: under 0 not even its middle is inside */
        const double wide = above ? -1 : over->out - INSIDE - part.shift_out,
                     back = above ? -1 : over->back - INSIDE + part.shift_front,
                     fore = above    ? -1
                            : closed ? over->front - INSIDE - part.shift_front
                                     : r.fore;

        if (std::min({wide, back, fore}) < 0) {
            if (first || (closed && was_open)) {
                return part; /* it stands outside the hat, as a horn or a snout does */
            }
            out.rings.push_back({out.rings.back().at + 0.01, 0, 0, 0});
            changed = true;
            break;
        }
        changed = changed || wide < r.wide || fore < r.fore || back < r.back;
        out.rings.push_back({at, std::min(r.wide, wide), std::min(r.fore, fore), std::min(r.back, back)});
    }
    return changed ? out : part;
}
