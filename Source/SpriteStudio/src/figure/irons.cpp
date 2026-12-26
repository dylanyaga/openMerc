/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/irons.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "figure/extent.h"

namespace {

const Material IRON = {
        .name = "irons", .colour = {196, 202, 212}, .ambient = 18, .diffuse = 38, .shine = 125, .sharpness = 14};

/* where the bands are: the middle of each in percent of the bone, and how high it is, in pixels. At the wrist it is below
   any sleeve. */
struct Band {
    const char *name;
    Bone bone;
    double at, high;
};
constexpr Band BANDS[] = {
        {"Head iron", Bone::Head, 76, 2.2}, {"Wrist iron", Bone::Hand, 5, 2.4}, {"Ankle iron", Bone::Shin, 80, 3}};

constexpr double THICK = 0.9; /* pixels it stands out */

double bone_length(const Body &b, Bone bone)
{
    return bone == Bone::Head ? b.head : bone == Bone::Hand ? b.hand : b.shin;
}

/* half as high as the band is, in percent of the bone */
double half_height(const Band &b, const Body &body)
{
    return b.high / 2 / bone_length(body, b.bone) * 100;
}

/* around the middle of the head; not a braid beside it, a ponytail behind it or a nose before it */
bool on_skull(const Part &p)
{
    const Ring &top = p.rings.back();

    return p.bone == Bone::Head && top.wide > std::abs(p.shift_out) && top.fore + p.shift_front > 0 &&
           top.back - p.shift_front > 0;
}

/* The band is closed on top, so what ends inside it would not be seen above the forehead. His hair goes on to the top of
   the band, as wide as the head, and bulges out of it; if none does, being bald or having a mohawk, his skull does. */
void head_through(Figure &seen, const Band &band)
{
    constexpr double BULGE = 2.2; /* pixels */
    const std::optional<Extent> e = largest_at(seen, band.bone, Side::Right, band.at);
    const double top = band.at + half_height(band, seen.body);
    Part *skull = nullptr;
    bool haired = false;
    const auto goes_through = [&](Part &p) {
        p.rings.push_back({top, (e->out + e->in) / 2, e->front - p.shift_front, e->back + p.shift_front});
        p.round_end = std::max(p.round_end, BULGE);
    };

    if (!e) {
        return;
    }
    for (Part &p : seen.parts) {
        if (!on_skull(p)) {
            continue;
        }
        if (p.worn_at != Place::Hair) {
            skull = skull && skull->rings.back().at >= p.rings.back().at ? skull : &p;
        } else if (p.rings.back().at < top) {
            goes_through(p);
            haired = true;
        } else {
            haired = haired || p.rings.back().wide > (e->out + e->in) / 4; /* it covers more than half of him */
        }
    }
    if (skull && !haired && skull->rings.back().at < top) {
        goes_through(*skull);
    }
}

} // namespace

Figure disarmed(Figure figure)
{
    std::erase_if(figure.parts, [](const Part &p) { return p.bone == Bone::Weapon || p.place == Place::Hat; });
    std::erase_if(figure.worn, [](const Worn &w) { return w.place == Place::Weapon || w.place == Place::Hat; });
    return figure;
}

void put_in_irons(Figure &seen)
{
    std::vector<Part> bands;

    head_through(seen, BANDS[0]);
    for (const Band &b : BANDS) {
        for (const Side side : {Side::Right, Side::Left}) {
            const std::optional<Extent> e = largest_at(seen, b.bone, side, b.at);

            if (!e || (!is_paired(b.bone) && side == Side::Left)) {
                continue;
            }
            const double half = half_height(b, seen.body);
            const double front = e->front + THICK, back = e->back + THICK, out = e->out + THICK, in = e->in + THICK;
            Part p;

            p.name = b.name;
            p.bone = b.bone;
            p.side = is_paired(b.bone) ? side : Side::Middle;
            p.material = seen.materials.size();
            p.square = 15;
            p.shift_out = (out - in) / 2;
            p.rings = {{b.at - half, (out + in) / 2, front, back}, {b.at + half, (out + in) / 2, front, back}};
            bands.push_back(p);
        }
    }
    if (!bands.empty()) {
        seen.materials.push_back(IRON);
        seen.parts.insert(seen.parts.end(), bands.begin(), bands.end());
    }
}
