/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/surface.h"

#include <algorithm>
#include <numbers>

namespace {

constexpr int AROUND = 16;   /* corners around a part */
constexpr int BETWEEN = 3;   /* steps from ring to ring */
constexpr int ROUND_END = 3; /* steps of a round end */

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

/* a cross-section on its way along the bone: the ring, and pixels beyond it (the round ends) */
struct Slice {
    Ring ring;
    double beyond = 0;
};

std::vector<Slice> slices(const Part &p)
{
    std::vector<Slice> out;
    const auto end = [&out](const Ring &r, double bulge, int step) {
        /* a quarter of an ellipse, from the point (step 0) to the full ring (ROUND_END) */
        const double a = std::numbers::pi / 2 * step / ROUND_END, w = std::sin(a);

        out.push_back({{r.at, r.wide * w, r.fore * w, r.back * w}, bulge * std::cos(a)});
    };

    for (int i = 0; i < ROUND_END; i++) {
        end(p.rings.front(), -p.round_start, i);
    }
    for (size_t i = 0; i + 1 < p.rings.size(); i++) {
        for (int k = 0; k < BETWEEN; k++) {
            out.push_back({outline_at(p.rings, std::lerp(p.rings[i].at, p.rings[i + 1].at, (double)k / BETWEEN))});
        }
    }
    for (int i = ROUND_END; i >= 0; i--) {
        end(p.rings.back(), p.round_end, i);
    }
    return out;
}

/* a corner of a cross-section, as shares of its widths */
struct Around {
    double front, out;
};

/* from the front to `out` and on, round or as square as asked for: the widths stay the same */
std::array<Around, AROUND> around_ring(double square)
{
    const double bend = 1 - 0.85 * square / 100;
    const auto bent = [bend](double v) {
        return std::copysign(std::pow(std::abs(v), bend), v);
    };
    std::array<Around, AROUND> out;

    for (size_t k = 0; k < out.size(); k++) {
        const double a = 2 * std::numbers::pi * (double)k / AROUND;

        out[k] = {bent(std::cos(a)), bent(std::sin(a))};
    }
    return out;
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

void add_part(Surface &surface, const Part &part, const PlacedBone &bone)
{
    const int first = (int)surface.corners.size();
    const std::vector<Slice> all = slices(part);
    const Vec3 shift = bone.front * part.shift_front + bone.out * part.shift_out;
    /* the corners go around from the front to `out`: seen from outside that is one way on his left, the other on his
       right */
    const bool turned = dot(cross(bone.front, bone.out), bone.along) < 0;

    const std::array<Around, AROUND> around = around_ring(part.square);

    for (const Slice &s : all) {
        const Vec3 middle = bone.point(s.ring.at) + bone.along * s.beyond + shift;

        for (const Around &a : around) {
            const double front = a.front * (a.front > 0 ? s.ring.fore : s.ring.back);

            surface.corners.push_back({middle + bone.front * front + bone.out * (a.out * s.ring.wide), {}});
        }
    }
    const auto triangle = [&](int a, int b, int c) {
        if (turned) {
            std::swap(b, c);
        }
        const Vec3 &p = surface.corners[(size_t)a].at;
        const Vec3 n = cross(surface.corners[(size_t)b].at - p, surface.corners[(size_t)c].at - p); /* by its size */

        if (dot(n, n) > 0) { /* the ends come to a point: half of the triangles there are none */
            for (const int k : {a, b, c}) {
                surface.corners[(size_t)k].normal += n;
            }
            surface.triangles.push_back({{a, b, c}, (int)part.material});
        }
    };

    for (int i = 0; i + 1 < (int)all.size(); i++) {
        for (int k = 0; k < AROUND; k++) {
            const int a = first + i * AROUND + k, b = first + i * AROUND + (k + 1) % AROUND;

            triangle(a, b, b + AROUND);
            triangle(a, b + AROUND, a + AROUND);
        }
    }
    for (size_t i = (size_t)first; i < surface.corners.size(); i++) {
        surface.corners[i].normal = unit(surface.corners[i].normal);
    }
}

Surface figure_surface(const Figure &figure, const Pose &pose)
{
    const Skeleton skeleton = place_bones(figure.body, pose);
    Surface s;

    for (const Part &p : figure.parts) {
        for (const Side side : {Side::Right, Side::Left}) {
            const bool middle = p.side == Side::Middle && side == Side::Right;

            if (p.side == side || p.side == Side::Both || middle) {
                add_part(s, p, skeleton.bone(p.bone, side));
            }
        }
    }
    return s;
}
