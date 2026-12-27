/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/cloth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "figure/cloak.h"
#include "figure/extent.h"
#include "figure/skin.h"

namespace {

constexpr int CLOTH_FINE = 5;  /* steps from ring to ring */
constexpr double GROUND = 0.4; /* pixels: cloth is off the ground */

/* How far an outline around 0, 0 reaches into each of these directions when it goes tightly around the points and is
   nowhere hollow. */
constexpr int WAYS = 32;
using Outline = std::array<double, WAYS>;

struct Way {
    double x, y;
};

const std::array<Way, WAYS> &ways()
{
    static const std::array<Way, WAYS> all = [] {
        std::array<Way, WAYS> out;

        for (int i = 0; i < WAYS; i++) {
            const double a = 2 * std::numbers::pi * i / WAYS;

            out[(size_t)i] = {std::cos(a), std::sin(a)};
        }
        return out;
    }();

    return all;
}

/* the outline around what is under a cross-section, `legs` as seen from its middle; an open cloak is pushed only by what
   is behind him */
Outline outline_around(const std::vector<Vec3> &legs, Hang hang, const Vec3 &front)
{
    Outline outline{};

    for (const Vec3 &leg : legs) {
        if (hang != Hang::Closed && dot(leg, front) > 0) {
            continue;
        }
        for (size_t w = 0; w < WAYS; w++) {
            outline[w] = std::max(outline[w], leg.x * ways()[w].x + leg.y * ways()[w].y + CLOTH_THICK);
        }
    }
    return outline;
}

/* how far out the outline is in this direction */
double pushed_out(const Outline &outline, double x, double y)
{
    double out = LONGEST;

    for (size_t w = 0; w < WAYS; w++) {
        const double toward = x * ways()[w].x + y * ways()[w].y;

        if (toward > 0.05) {
            out = std::min(out, outline[w] / toward);
        }
    }
    return out;
}

Vec3 at_height(const Vec3 &low, const Vec3 &up, double z)
{
    return low + (up - low) * ((z - low.z) / (up.z - low.z));
}

/* how far up and down a leg pushes hanging cloth: one that is between two slices pushes both of them */
double reach_of(const std::vector<Slice> &all, double length)
{
    double reach = 1.5;

    for (size_t i = 1; i < all.size(); i++) {
        reach = std::max(reach, (all[i].ring.at - all[i - 1].ring.at) / 100 * length);
    }
    return reach;
}

/* what there is of the legs beside a slice of cloth, as seen from its middle */
std::vector<Vec3> beside(const Lines &legs, const Vec3 &middle, double reach)
{
    std::vector<Vec3> out;

    for (const Line &leg : legs) {
        const Vec3 up = leg.b - middle, low = leg.a - middle;

        if (low.z <= reach && up.z >= -reach) {
            out.push_back(up.z > reach ? at_height(low, up, reach) : up);
            out.push_back(low.z < -reach ? at_height(low, up, -reach) : low);
        }
    }
    return out;
}

void keep_off_ground(Skin &skin)
{
    for (Vec3 &c : skin.corners) {
        c.z = std::max(c.z, GROUND);
    }
}

/* the cross-sections of a skin, as cloth; `bone_at` says on which bone each lies */
template <class BoneAt> void cloth_rings(std::vector<ClothRing> &out, Skin &skin, const BoneAt &bone_at)
{
    const auto around = (size_t)skin.around;

    for (size_t i = 0; i < skin.slices.size(); i++) {
        const PlacedBone bone = bone_at(i);

        out.push_back({&skin.corners[i * around], around, bone.from, bone.along, bone.front, bone.out});
    }
}

/* cuts the lower edge of a cloak; there it closes no more, its two sides lie against each other */
void point_down(Skin &skin, const PlacedBone &hips)
{
    const auto around = (size_t)skin.around;
    std::vector<ClothRing> cloth;

    cloth_rings(cloth, skin, [&](size_t) { return hips; });
    const auto first = std::ranges::find(skin.slices, false, &Slice::closes) - skin.slices.begin();
    const std::vector<ClothRing> hanging(cloth.begin() + first, cloth.end());

    cut_to_point(hanging, hips.front * CLOTH_THICK);
    for (size_t k = 0; k < (size_t)first * around; k++) {
        skin.corners[k] = hanging.front().corners[k % around];
    }
}

} // namespace

void lines_along(Lines &out, const Skin &skin)
{
    const auto around = (size_t)skin.around;

    for (size_t i = around; i < skin.corners.size(); i++) {
        out.push_back({skin.corners[i - around], skin.corners[i]});
    }
}

void hangs_over(Lines &under, const Skin &skin)
{
    const auto first = (std::ptrdiff_t)under.size();

    lines_along(under, skin);
    for (auto line = under.begin() + first; line != under.end(); ++line) {
        if (!(line->a.z < line->b.z)) {
            std::swap(line->a, line->b);
        }
    }
}

Skin flap_of(const Part &part, const PlacedBone &hips, const Lines &under, const Mesh &mesh)
{
    const Mesh fine = mesh_for(part, {mesh.around, CLOTH_FINE, mesh.round_end}, hips.length);
    const std::vector<Slice> all = slices(part, fine);
    const size_t around = (size_t)fine.around;
    const Vec3 away = hips.front * (part.shift_front < 0 ? -1 : 1);
    const double reach = reach_of(all, hips.length);
    Corners corners = corners_of(all, part, hips, fine.around);
    double pushed = 0; /* so far, from the waist down: from there it falls straight */

    for (size_t i = all.size(); i-- > 0;) {
        for (const Vec3 &leg : beside(under, hips.point(all[i].ring.at) + hips.front * part.shift_front, reach)) {
            pushed = std::max(pushed, dot(leg, away) + CLOTH_THICK);
        }
        for (size_t k = 0; k < around; k++) {
            Vec3 &c = corners[i * around + k];

            c += away * pushed;
            c.z = std::max(c.z, GROUND);
        }
    }
    Skin skin{corners, fine.around, all};

    raise_fur(skin, part, hips);
    keep_off_ground(skin);
    return skin;
}

Skin cloth_of(const Part &part, const PlacedBone &hips, const Lines &under, double trail, const Mesh &mesh)
{
    const Mesh fine = mesh_for(part, {CLOTH_AROUND, CLOTH_FINE, mesh.round_end}, hips.length);
    const std::vector<Slice> all = slices(part, fine);
    const auto around = (size_t)fine.around, round_end = (size_t)fine.round_end;
    const double turn = part.hang == Hang::Open ? trail * std::numbers::pi / 180 : 0;
    const auto blown = [&](const Vec3 &p) {
        const double below = std::max(0.0, hips.from.z - p.z);

        return p - hips.front * (below * std::sin(turn)) + hips.along * (below * (1 - std::cos(turn)));
    };
    Corners corners = corners_of(all, part, hips, fine.around);
    /* how far out the legs have pushed it higher up: from there it falls straight */
    std::vector<double> above(around, 0), hem(around, 0);
    const double reach_up = reach_of(all, hips.length);
    const size_t waist = all.size() - 1 - (part.hinged ? 0 : round_end); /* above it is only its end */

    for (Vec3 &c : corners) {
        c = blown(c);
    }
    for (size_t i = waist; i-- > 0;) {
        const Vec3 middle = blown(hips.point(all[i].ring.at) + hips.front * part.shift_front);
        const bool end = i < round_end; /* the lower end closes under the hem */
        const Outline outline =
                end ? Outline{} : outline_around(beside(under, middle, reach_up), part.hang, hips.front);

        for (size_t k = 0; k < around; k++) {
            Vec3 &c = corners[i * around + k];
            const Vec3 off = c - middle;
            const double rest = std::hypot(off.x, off.y);

            c.z = std::max(c.z, GROUND);
            if (rest <= 0) {
                continue;
            }
            const double x = off.x / rest, y = off.y / rest;
            double out;

            if (end) {
                out = hem[k] * std::sin(std::numbers::pi / 2 * (double)i / fine.round_end);
            } else {
                above[k] = std::max(above[k], pushed_out(outline, x, y));
                out = hem[k] = std::max(rest, above[k]);
            }
            c.x = middle.x + x * out;
            c.y = middle.y + y * out;
        }
    }
    Skin skin{corners, fine.around, all};

    if (part.pointed) {
        point_down(skin, hips);
    }
    raise_fur(skin, part, hips);
    keep_off_ground(skin);
    return skin;
}

void lay_on_him(Cloak &cloak, Skin &lower, const std::vector<Lines> &arms, const PlacedBone &hips,
                const PlacedBone &torso)
{
    const auto last = (double)(cloak.hinge.slices.size() - 1);
    std::vector<ClothRing> rings;

    cloth_rings(rings, lower, [&](size_t) { return hips; });
    cloth_rings(rings, cloak.hinge, [&](size_t i) { return bone_between(hips, torso, (double)i / last); });
    cloth_rings(rings, cloak.upper, [&](size_t) { return torso; });
    slant_to_hips(rings, lower.slices.size() - 1);
    fall_behind(rings, arms);
}
