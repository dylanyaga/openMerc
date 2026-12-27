/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/over_arms.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "figure/extent.h"

namespace {

constexpr double STEP = 0.5; /* pixels from one place across the cloth to the next */
constexpr int MIDDLE = 80, COUNT = 2 * MIDDLE + 1;
constexpr double STEEP = 1; /* a pixel nearer to the arm it is at most so much farther back: it does not fold */
/* pixels: pushed so far it is a sheet behind the arm; before that its front fills up his back */
constexpr double THIN = 1.5;
constexpr size_t EDGE = 2;           /* places: there an arm that only hangs lies against the cloth */
constexpr double GIVEN = 1;          /* pixels an arm is behind the cloth when that is out of its way */
constexpr double LEAST_REACH = 0.75; /* pixels up and down that count as beside a cross-section */
constexpr double NOT_THERE = -std::numeric_limits<double>::infinity();

using Across = std::array<double, COUNT>;

struct Position {
    double out, back, up;
};

Position seen_from(const ClothRing &r, const Vec3 &at)
{
    const Vec3 d = at - r.from;

    return {dot(d, r.out), -dot(d, r.front), dot(d, r.along)};
}

double at_place(double out)
{
    return std::clamp(out / STEP + MIDDLE, 0.0, COUNT - 1.0);
}

double pushed_at(const Across &a, double out)
{
    const double at = at_place(out);
    const size_t i = std::min((size_t)at, (size_t)COUNT - 2);

    return std::lerp(a[i], a[i + 1], at - (double)i);
}

/* how far back the cloth is at each place across it */
Across back_of(const ClothRing &r)
{
    Across back;

    back.fill(NOT_THERE);
    for (size_t k = 0; k < r.around; k++) {
        Position a = seen_from(r, r.corners[k]), b = seen_from(r, r.corners[(k + 1) % r.around]);

        if (a.out > b.out) {
            std::swap(a, b);
        }
        for (int i = (int)std::ceil(at_place(a.out)); i <= (int)at_place(b.out); i++) {
            const double out = (i - MIDDLE) * STEP, wide = b.out - a.out;
            const double share = wide > 0 ? std::clamp((out - a.out) / wide, 0.0, 1.0) : 0;

            back[(size_t)i] = std::max(back[(size_t)i], std::lerp(a.back, b.back, share));
        }
    }
    return back;
}

/* a cross-section, how far back it is, and what counts as beside it */
struct Beside {
    ClothRing ring;
    Across back;
    double up, reach;
};

/* is this place on the cloth, and not at its edge? */
bool inside(const Across &back, size_t k)
{
    return k >= EDGE && k + EDGE < COUNT && back[k - EDGE] != NOT_THERE && back[k + EDGE] != NOT_THERE;
}

/* tells the place and the pixels, for each of these lines that is beside it: how far behind the cloth it is there */
template <class Tell> void behind(const Beside &r, const std::vector<Line> &lines, const Tell &tell)
{
    for (const Line &l : lines) {
        Position a = seen_from(r.ring, l.a), b = seen_from(r.ring, l.b);

        if (a.up > b.up) {
            std::swap(a, b);
        }
        if (b.up < r.up - r.reach || a.up > r.up + r.reach) {
            continue;
        }
        for (const double height : {r.up - r.reach, r.up, r.up + r.reach}) {
            const double t = b.up > a.up ? std::clamp((height - a.up) / (b.up - a.up), 0.0, 1.0) : 0;
            const auto k = (size_t)std::lround(at_place(std::lerp(a.out, b.out, t)));

            if (r.back[k] != NOT_THERE) {
                tell(k, std::lerp(a.back, b.back, t) - r.back[k]);
            }
        }
    }
}

/* the cross-sections of the cloth, each beside the one above it by so many pixels (0 at the last) */
std::vector<Beside> beside_each_other(const std::vector<ClothRing> &cloth, const std::vector<double> &gap)
{
    std::vector<Beside> out;

    for (size_t i = 0; i < cloth.size(); i++) {
        out.push_back({cloth[i], back_of(cloth[i]), seen_from(cloth[i], cloth[i].middle()).up,
                       std::max({LEAST_REACH, gap[i] / 2, i > 0 ? gap[i - 1] / 2 : 0})});
    }
    return out;
}

/* how far this arm alone pushes the cloth back; `pushed` is by how much what was there before does */
void push(std::vector<Across> &pushed, const std::vector<Beside> &rings, const Lines &arm)
{
    double most = 0;

    for (const Beside &r : rings) {
        behind(r, arm, [&](size_t k, double by) {
            if (inside(r.back, k)) {
                most = std::max(most, by);
            }
        });
    }
    const double share = std::min(1.0, most / GIVEN); /* it gives way little by little, or it would jump */

    for (size_t i = 0; i < rings.size() && share > 0; i++) {
        behind(rings[i], arm,
               [&](size_t k, double by) { pushed[i][k] = std::max(pushed[i][k], share * (by + CLOTH_THICK)); });
    }
}

/* What is pushed takes the cloth around it along: all that is below, as it falls straight, and at a slant what is beside
   and above. */
void smooth_out(std::vector<Across> &pushed, const std::vector<double> &gap)
{
    double from_top = 0;

    for (size_t i = pushed.size(); i-- > 0;) {
        Across &here = pushed[i];

        if (i + 1 < pushed.size()) {
            from_top += gap[i];
            for (size_t k = 0; k < COUNT; k++) {
                here[k] = std::max(here[k], pushed[i + 1][k]);
            }
        }
        for (double &by : here) { /* it stays on his shoulders */
            by = std::min(by, STEEP * from_top);
        }
        for (size_t k = 1; k < COUNT; k++) {
            here[k] = std::max(here[k], here[k - 1] - STEEP * STEP);
        }
        for (size_t k = COUNT - 1; k-- > 0;) {
            here[k] = std::max(here[k], here[k + 1] - STEEP * STEP);
        }
    }
    for (size_t i = 0; i + 1 < pushed.size(); i++) {
        for (size_t k = 0; k < COUNT; k++) {
            pushed[i + 1][k] = std::max(pushed[i + 1][k], pushed[i][k] - STEEP * gap[i]);
        }
    }
}

/* moves the corners of a cross-section back */
void move_back(const Beside &r, const Across &pushed)
{
    for (size_t k = 0; k < r.ring.around; k++) {
        const Position p = seen_from(r.ring, r.ring.corners[k]);
        const double by = pushed_at(pushed, p.out);

        if (by <= 0) {
            continue;
        }
        const double outside = r.back[(size_t)std::lround(at_place(p.out))];
        const double thin = std::max(p.back, outside - CLOTH_THICK);

        r.ring.corners[k] += r.ring.front * -(by + (thin - p.back) * std::min(1.0, by / THIN));
    }
}

} // namespace

void fall_behind(const std::vector<ClothRing> &cloth, const std::vector<Lines> &arms)
{
    std::vector<double> gap(cloth.size(), 0); /* pixels to the next one up */

    for (size_t i = 0; i + 1 < cloth.size(); i++) {
        gap[i] = length(cloth[i + 1].middle() - cloth[i].middle());
    }
    const std::vector<Beside> rings = beside_each_other(cloth, gap);
    std::vector<Across> pushed(cloth.size(), Across{});

    for (const Lines &arm : arms) {
        push(pushed, rings, arm);
    }
    smooth_out(pushed, gap);
    for (size_t i = 0; i < rings.size(); i++) {
        move_back(rings[i], pushed[i]);
    }
}
