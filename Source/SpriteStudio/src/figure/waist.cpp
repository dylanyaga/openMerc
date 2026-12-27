/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/waist.h"

#include <algorithm>
#include <cmath>

#include "figure/layers.h"
#include "figure/outline.h"

namespace {

/* a cross-section of the arc between the two halves */
struct HingeRing {
    Part part; /* its shift and how square it is */
    Ring ring;
};

/* its cross-section `t` of the way from the lower to the upper half */
HingeRing hinge_ring(const Part &below, const Part &above, double t)
{
    const Ring &a = below.rings.back(), &b = above.rings.front();
    HingeRing out{below, {0, std::lerp(a.wide, b.wide, t), std::lerp(a.fore, b.fore, t), std::lerp(a.back, b.back, t)}};

    out.part.square = std::lerp(below.square, above.square, t);
    out.part.shift_front = std::lerp(below.shift_front, above.shift_front, t);
    out.part.shift_out = std::lerp(below.shift_out, above.shift_out, t);
    return out;
}

/* the arc, from the lower half up */
Skin hinge_of(const Part &below, const Part &above, const PlacedBone &hips, const PlacedBone &torso)
{
    constexpr int STEPS = 10;
    const auto bone_at = [&](size_t i) {
        return bone_between(hips, torso, (double)i / STEPS);
    };
    Skin skin{{}, mesh_for(below, {CLOTH_AROUND}, hips.length).around, {}};

    for (size_t i = 0; i <= STEPS; i++) {
        const HingeRing at = hinge_ring(below, above, (double)i / STEPS);

        skin.slices.push_back({at.ring});
        for (const Vec3 &c : corners_of({skin.slices.back()}, at.part, bone_at(i), skin.around)) {
            skin.corners.push_back(c);
        }
    }
    raise_fur(skin, above, bone_at);
    return skin;
}

/* does it go on above the waist, so that something on the torso can continue it? */
bool crosses_waist(const Part &cloth)
{
    return cloth.rings.front().at < 0 && cloth.rings.back().at >= 0;
}

/* a part on the torso that reaches down to the waist and is of this cloth's material */
bool meets_at_waist(const Part &p, const Part &cloth)
{
    return p.bone == Bone::Torso && p.material == cloth.material && p.rings.front().at <= 0 && p.rings.back().at > 0;
}

/* the part on the torso that a hanging cloak goes on from: of the same thing, the one that reaches down to the waist */
Part *upper_half(std::vector<Part> &parts, const Part &cloak)
{
    if (cloak.hang != Hang::Open || !crosses_waist(cloak)) {
        return nullptr;
    }
    const auto found = std::ranges::find_if(
            parts, [&cloak](const Part &p) { return meets_at_waist(p, cloak) && p.worn_at == cloak.worn_at; });

    return found == parts.end() ? nullptr : &*found;
}

/* His trunk, if this is a robe, a dress or a tunic that covers it as well: it hangs all around him from the hips on, and
   above them his trunk has its cloth. */
const Part *trunk_in(const std::vector<Part> &parts, const Part &robe)
{
    if (robe.hang != Hang::Closed || !crosses_waist(robe)) {
        return nullptr;
    }
    const auto found = std::ranges::find_if(parts, [&robe](const Part &p) {
        return meets_at_waist(p, robe) && p.worn_at == Place::Body && p.cloth_of == robe.cloth_of;
    });

    return found == parts.end() ? nullptr : &*found;
}

/* takes off what reaches past the waist, so that both halves of a cloak end where the hinge begins */
void end_at_waist(Part &part)
{
    const Ring waist = outline_at(part.rings, 0);
    const bool below = part.bone == Bone::Hips;

    std::erase_if(part.rings, [below](const Ring &r) { return below ? r.at >= 0 : r.at <= 0; });
    part.rings.insert(below ? part.rings.end() : part.rings.begin(), waist);
    part.hinged = true;
}

/* the upper end of a robe that ends at the waist, as wide on his trunk as it is there */
Part end_on_trunk(const Part &robe)
{
    Part end = robe;
    const Ring waist = robe.rings.back();

    end.bone = Bone::Torso;
    end.rings = {waist, {100, waist.wide, waist.fore, waist.back}};
    return end;
}

} // namespace

PlacedBone bone_between(const PlacedBone &a, const PlacedBone &b, double share)
{
    const auto part_way = [share](const Vec3 &v, const Vec3 &w) {
        return v + (w - v) * share;
    };
    PlacedBone out = a;

    out.along = unit(part_way(a.along, b.along));
    out.front = part_way(a.front, b.front);
    out.front = unit(out.front - out.along * dot(out.front, out.along));
    out.out = cross(out.along, out.front) * (dot(cross(a.along, a.front), a.out) < 0 ? -1 : 1);
    return out;
}

std::vector<Cloak> cut_cloaks(std::vector<Part> &parts, const PlacedBone &hips, const PlacedBone &torso)
{
    std::vector<Cloak> out;

    for (Part &below : parts) {
        if (Part *const above = upper_half(parts, below)) {
            end_at_waist(below);
            end_at_waist(*above);
            out.push_back({&below, above, hinge_of(below, *above, hips, torso), {}});
        }
    }
    return out;
}

std::vector<Robe> cut_robes(std::vector<Part> &parts, const PlacedBone &hips, const PlacedBone &torso)
{
    std::vector<Robe> out;

    for (Part &below : parts) {
        const Part *const trunk = trunk_in(parts, below);

        if (!trunk) {
            continue;
        }
        const Part whole = below;

        end_at_waist(below);
        const Part above = end_on_trunk(below);
        Skin hinge = hinge_of(below, above, hips, torso);

        hinge.slices.push_back({outline_at(trunk->rings, 0)}); /* and in to him */
        for (const Vec3 &c : corners_of({hinge.slices.back()}, *trunk, torso, hinge.around)) {
            hinge.corners.push_back(c);
        }
        out.push_back({&below, whole, above, hinge});
    }
    return out;
}

void press_under_arc(Corners &corners, const Part &below, const Part &above, const PlacedBone &hips,
                     const PlacedBone &torso, double by)
{
    for (Vec3 &c : corners) {
        const Vec3 d = c - hips.from;
        double low = 0, high = 1;

        if (dot(d, hips.along) <= 0 || dot(d, torso.along) >= 0) {
            continue;
        }
        for (int i = 0; i < 12; i++) { /* the way between the two bones on whose plane it lies */
            const double middle = (low + high) / 2;

            (dot(d, bone_between(hips, torso, middle).along) > 0 ? low : high) = middle;
        }
        const HingeRing at = hinge_ring(below, above, low);

        c = pressed_in(c, bone_between(hips, torso, low), at.part, at.ring, by);
    }
}
