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

    for (const Band &b : BANDS) {
        for (const Side side : {Side::Right, Side::Left}) {
            const std::optional<Extent> e = largest_at(seen, b.bone, side, b.at);

            if (!e || (!is_paired(b.bone) && side == Side::Left)) {
                continue;
            }
            const double half = b.high / 2 / bone_length(seen.body, b.bone) * 100;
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
