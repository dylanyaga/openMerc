/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/skin.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "figure/fur.h"
#include "figure/layers.h"
#include "figure/outline.h"

namespace {

constexpr double FUR_FINE = 0.5; /* pixels from one corner of a fur to the next */
constexpr int FUR_AROUND = 96;   /* corners, at most; and in both halves of a cloak, which have to meet */

/* An arm's and a leg's bones lead down him, and a spider's rear part to its end; the others lead up. */
bool leads_down(Bone b)
{
    return is_paired(b) || b == Bone::Abdomen;
}

} // namespace

std::vector<Slice> slices(const Part &p, const Mesh &mesh, const std::vector<double> &also)
{
    std::vector<Slice> out;
    std::vector<double> places;
    const bool below = p.hinged && p.bone == Bone::Hips, above = p.hinged && !below; /* no end at the waist */
    const auto end = [&](const Ring &r, double bulge, int step) {
        /* a quarter of an ellipse, from the point (step 0) to the full ring */
        const double a = std::numbers::pi / 2 * step / mesh.round_end, w = std::sin(a);

        out.push_back({r.shrunk(w), bulge * std::cos(a), step < mesh.round_end});
    };

    for (int i = 0; i < mesh.round_end && !above; i++) {
        end(p.rings.front(), -p.round_start, i);
    }
    for (size_t i = 0; i + 1 < p.rings.size(); i++) {
        for (int k = 0; k < mesh.between; k++) {
            places.push_back(std::lerp(p.rings[i].at, p.rings[i + 1].at, (double)k / mesh.between));
        }
    }
    for (const double at : also) {
        if (at > p.rings.front().at && at < p.rings.back().at) {
            places.push_back(at);
        }
    }
    std::ranges::sort(places);
    for (const double at : places) {
        out.push_back({outline_at(p.rings, at)});
    }
    for (int i = mesh.round_end; i >= (below ? mesh.round_end : 0); i--) {
        end(p.rings.back(), p.round_end, i);
    }
    return out;
}

/* a tear or a tuft is seen only as well as the part is cut into triangles: about one to a pixel, two for a tuft */
Mesh mesh_for(const Part &part, const Mesh &mesh, double bone_length)
{
    double gap = 0, girth = 0;

    for (size_t i = 0; i + 1 < part.rings.size(); i++) {
        gap = std::max(gap, (part.rings[i + 1].at - part.rings[i].at) / 100 * bone_length);
    }
    if (part.furry) {
        for (const Ring &r : part.rings) {
            girth = std::max(girth, r.girth());
        }
        const int around = part.hinged ? FUR_AROUND : std::min(FUR_AROUND, 2 * (int)std::ceil(girth / FUR_FINE / 2));

        return {std::max(mesh.around, around), std::max(mesh.between, (int)std::ceil(gap / FUR_FINE)), mesh.round_end};
    }
    return part.torn > 0
                   ? Mesh{std::max(mesh.around, 48), std::max(mesh.between, (int)std::ceil(gap / 0.8)), mesh.round_end}
                   : mesh;
}

std::vector<Around> around_ring(double square, int corners)
{
    const double bend = roundness(square);
    const auto bent = [bend](double v) {
        return std::copysign(std::pow(std::abs(v), bend), v);
    };
    std::vector<Around> out;

    for (int k = 0; k < corners; k++) {
        const double a = 2 * std::numbers::pi * k / corners;

        out.push_back({bent(std::cos(a)), bent(std::sin(a))});
    }
    return out;
}

Corners corners_of(const std::vector<Slice> &all, const Part &part, const PlacedBone &bone, int corners)
{
    const Vec3 shift = bone.front * part.shift_front + bone.out * part.shift_out;
    const std::vector<Around> around = around_ring(part.square, corners);
    Corners out;

    for (const Slice &s : all) {
        const Vec3 middle = bone.point(s.ring.at) + bone.along * s.beyond + shift;

        for (const Around &a : around) {
            out.push_back(middle + bone.front * (a.front * s.ring.towards(a.front)) + bone.out * (a.out * s.ring.wide));
        }
    }
    return out;
}

double below_top(Bone b, double along, double bone_length)
{
    return leads_down(b) ? along : bone_length - along;
}

void raise_fur(Skin &skin, const Part &part, const BoneAt &bone_at)
{
    if (!part.furry) {
        return;
    }
    /* one that all its cross-sections have: the widest; of a cloak the one at the waist, which both halves have */
    const Ring ring = part.hinged ? outline_at(part.rings, 0) : *std::ranges::max_element(part.rings, {}, &Ring::girth);
    const auto around = (size_t)skin.around;
    std::vector<Vec3> outline;

    for (const Around &a : around_ring(part.square, skin.around)) {
        outline.push_back({a.front * ring.towards(a.front), a.out * ring.wide, 0});
    }
    const Pelt pelt(outline);
    /* what is his own skin has no edge, nor has a cloak at its waist */
    const bool down = leads_down(part.bone);
    const bool edge = part.worn_at != Place::Body && !(part.hinged && part.bone == Bone::Torso);
    size_t first = 0, last = skin.slices.size() - 1;

    while (skin.slices[first].closes) {
        first++;
    }
    while (skin.slices[last].closes) {
        last--;
    }
    const Corners was = skin.corners;

    for (size_t i = first; i <= last; i++) {
        const PlacedBone bone = bone_at(i);
        const double at = below_top(part.bone, skin.slices[i].ring.at / 100 * bone.length, bone.length);
        const Vec3 *const old = &was[i * around];
        Vec3 middle;

        for (size_t k = 0; k < around; k++) {
            middle += old[k] * (1 / (double)around);
        }
        for (size_t k = 0; k < around; k++) {
            Vec3 &c = skin.corners[i * around + k];
            const Vec3 across = cross(old[(k + 1) % around] - old[(k + around - 1) % around], bone.along);
            const double size = length(across) * (dot(across, old[k] - middle) < 0 ? -1 : 1);

            if (size != 0) {
                c += across * (pelt.height(k, at) / size);
            }
            if (edge && i == (down ? last : first)) {
                c += bone.along * (pelt.hangs(k) * (down ? 1 : -1));
            }
        }
    }
}

void raise_fur(Skin &skin, const Part &part, const PlacedBone &bone)
{
    raise_fur(skin, part, [&bone](size_t) -> const PlacedBone & { return bone; });
}

Skin skin_of(const Part &part, const PlacedBone &bone, const Mesh &mesh, const std::vector<double> &rims)
{
    const Mesh fine =
            mesh_for(part, part.hinged ? Mesh{CLOTH_AROUND, mesh.between, mesh.round_end} : mesh, bone.length);
    const std::vector<Slice> all = slices(part, fine, rims);
    Skin skin{corners_of(all, part, bone, fine.around), fine.around, all};

    raise_fur(skin, part, bone);
    return skin;
}

std::vector<double> rims_on(const Part &part, Side side, const std::vector<Part> &all, double bone_length)
{
    constexpr double BEYOND = 0.5; /* pixels */
    const double off = BEYOND / bone_length * 100;
    std::vector<double> out;

    for (const Part &p : all) {
        if (p.bone == part.bone && lies_over(p, side, part, side)) {
            const double low = p.rings.front().at, high = p.rings.back().at;

            out.insert(out.end(), {low - off, low, high, high + off});
        }
    }
    return out;
}
