/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/cloak.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double SLOPE = 0.35;     /* pixels cloth goes out for each pixel it falls */
constexpr double UNDER_WAIST = 5;  /* pixels: a push farther down makes no shelf */
constexpr double LONGER = 5;       /* pixels a pointed cloak hangs lower in the middle */
constexpr double SHORTER = 8;      /* and is higher at its sides */
constexpr double LEAST_LEFT = 0.1; /* the share that is left of a line, however short the cloak is */

/* a way out from the middle of a cross-section, as shares of its two directions */
struct Out {
    double front = 0, out = 0;

    Vec3 on(const ClothRing &r) const
    {
        return r.front * front + r.out * out;
    }
};

Vec3 middle_of(const ClothRing &r)
{
    Vec3 sum;

    for (size_t k = 0; k < r.around; k++) {
        sum += r.corners[k];
    }
    return sum * (1 / (double)r.around);
}

} // namespace

void slant_to_hips(const std::vector<ClothRing> &cloth, size_t waist)
{
    const ClothRing &at = cloth[waist];
    const Vec3 middle = middle_of(at);

    for (size_t k = 0; k < at.around; k++) {
        const Vec3 was = at.corners[k], off = was - middle;
        const double front = dot(off, at.front), out = dot(off, at.out), far = std::hypot(front, out);

        if (far <= 0 || front > 0) { /* the inner side is not seen, and follows nothing */
            continue;
        }
        const Out way = {front / far, out / far};
        const auto fallen = [&](size_t i) {
            return dot(was - cloth[i].corners[k], at.along);
        };
        const auto pushed = [&](size_t i) {
            return dot(cloth[i].corners[k] - was, way.on(at));
        };
        double need = 0;       /* pixels the waist has to go out */
        size_t lowest = waist; /* the cross-section that asks for it: down to there the cloth is on the slant */

        for (size_t i = waist; i-- > 0 && fallen(i) <= UNDER_WAIST;) {
            if (const double here = pushed(i) - SLOPE * fallen(i); here > need) {
                need = here;
                lowest = i;
            }
        }
        for (size_t i = lowest; i < waist; i++) {
            cloth[i].corners[k] += way.on(at) * (need + SLOPE * fallen(i) - pushed(i));
        }
        Vec3 last = was;
        double risen = 0;

        for (size_t i = waist; i < cloth.size(); i++) {
            Vec3 &c = cloth[i].corners[k];

            risen += length(c - last);
            last = c;
            c += way.on(cloth[i]) * std::max(0.0, need - SLOPE * risen);
        }
    }
}

void cut_to_point(const std::vector<ClothRing> &cloth, const Vec3 &inwards)
{
    const ClothRing &top = cloth.back();
    const size_t around = top.around, half = around / 2;
    const Vec3 middle = middle_of(top);
    double wide = 0;

    for (size_t k = 0; k < around; k++) {
        wide = std::max(wide, std::abs(dot(top.corners[k] - middle, top.out)));
    }
    for (size_t k = 0; k < around; k++) {
        const double aside = wide > 0 ? std::abs(dot(top.corners[k] - middle, top.out)) / wide : 0;
        std::vector<Vec3> line; /* from the top down */
        double whole = 0;

        for (size_t i = cloth.size(); i-- > 0;) {
            whole += line.empty() ? 0 : length(cloth[i].corners[k] - line.back());
            line.push_back(cloth[i].corners[k]);
        }
        if (whole <= 0) {
            continue;
        }
        const double share = std::max(LEAST_LEFT, (whole + std::lerp(LONGER, -SHORTER, aside)) / whole);
        double at = 0,
               passed = 0; /* pixels down the line as it was: this corner, and the end of the piece before `next` */
        size_t next = 1;

        for (size_t i = 1; i < line.size(); i++) {
            at += length(line[i] - line[i - 1]);
            double piece = length(line[next] - line[next - 1]);

            while (next + 1 < line.size() && passed + piece < at * share) {
                passed += piece;
                next++;
                piece = length(line[next] - line[next - 1]);
            }
            cloth[line.size() - 1 - i].corners[k] =
                    line[next - 1] + (line[next] - line[next - 1]) * (piece > 0 ? (at * share - passed) / piece : 0);
        }
    }
    /* its inner side would be seen under the shorter sides: it lies against the outer one there, and is free of it at half
       its height */
    for (size_t i = 0; 2 * i < cloth.size(); i++) {
        const double close = 1 - 2 * (double)i / (double)cloth.size();

        for (size_t k = 0; k < around; k++) {
            if (4 * k < around || 4 * k > 3 * around) {
                Vec3 &c = cloth[i].corners[k];

                c += (cloth[i].corners[(around + half - k) % around] + inwards - c) * close;
            }
        }
    }
}
