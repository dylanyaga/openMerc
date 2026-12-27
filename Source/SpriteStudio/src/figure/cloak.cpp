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

constexpr double SLOPE = 0.35;    /* pixels cloth goes out for each pixel it falls */
constexpr double UNDER_WAIST = 5; /* pixels: a push farther down makes no shelf */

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
