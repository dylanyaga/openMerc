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
#include <cstdint>
#include <numbers>
#include <optional>

#include "figure/clear_arms.h"
#include "figure/cloak.h"
#include "figure/edge.h"
#include "figure/extent.h"
#include "figure/fur.h"
#include "figure/irons.h"
#include "figure/layers.h"
#include "figure/over_arms.h"
#include "figure/worn.h"

namespace {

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
    bool closes = false; /* it only closes an end of the part */
};

/* `also`: places on the bone where there has to be one, whatever the mesh */
std::vector<Slice> slices(const Part &p, const Mesh &mesh, const std::vector<double> &also = {})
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

/* the corners of a part, cross-section by cross-section */
using Corners = std::vector<Vec3>;

/* rings of corners, `around` to a ring, from its lower end up; and the cross-sections they are made from */
struct Skin {
    Corners corners;
    int around;
    std::vector<Slice> slices;
};

/* What is missing of a torn part: its loose end hangs in tongues, and it has holes. Always the same for a name and a
   side, so it does not flicker while he moves. */
class Tatters {
  public:
    Tatters(const Part &part, Side side, double bone_length)
        : length(bone_length), loose(part.loose),
          low(is_paired(part.bone) ? part.rings.back().at : part.rings.front().at), dice(2166136261u + (uint32_t)side)
    {
        for (const char c : part.name) {
            dice = (dice ^ (uint8_t)c) * 16777619u;
        }
        const double long_is = (part.rings.back().at - part.rings.front().at) / 100 * length, share = part.torn / 100;
        double wide = 0;

        for (const Ring &r : part.rings) {
            wide = std::max(wide, r.girth());
        }
        girth = std::max(wide, 1.0);

        const int tongues = std::max(2, (int)std::lround(girth / 5));

        for (int i = 0; i < tongues; i++) { /* deep and shallow by turns */
            edge.push_back(long_is * share * between(0.55, 1));
            edge.push_back(long_is * share * between(0, 0.3));
        }
        const auto count = (int)std::lround(share * long_is * girth / 32);

        for (int i = 0; i < count; i++) {
            holes.push_back({between(0, 1), long_is * between(0.1, 0.92), between(0.8, 1.4) * (1 + share),
                             between(1.1, 2.2) * (1 + share)});
        }
    }
    /* at this share of the way around it, and this place on the bone */
    bool gone(double around, double at) const
    {
        const double up = std::abs(at - low) / 100 * length, on = around * (double)edge.size();
        const size_t i = (size_t)on % edge.size();

        if (loose && up < std::lerp(edge[i], edge[(i + 1) % edge.size()], on - std::floor(on))) {
            return true;
        }
        return std::ranges::any_of(holes, [&](const Hole &h) {
            const double away = std::remainder(around - h.around, 1) * girth;

            return std::hypot(away / h.wide, (up - h.up) / h.high) < 1;
        });
    }

  private:
    struct Hole {
        double around, up, wide, high; /* share of the way around; the others in pixels */
    };

    double between(double least, double most)
    {
        dice = dice * 1664525u + 1013904223u;
        return least + (most - least) * (double)(dice >> 16) / 65536;
    }

    double length;
    bool loose;
    double low, girth = 0; /* the place of its lower end on the bone; pixels around it */
    uint32_t dice;
    std::vector<double> edge; /* how far up it is torn, in pixels, at even steps around */
    std::vector<Hole> holes;
};

constexpr double FUR_FINE = 0.5; /* pixels from one corner of a fur to the next */
constexpr int FUR_AROUND = 96;   /* corners, at most; and in both halves of a cloak, which have to meet */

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

/* a corner of a cross-section, as shares of its widths */
struct Around {
    double front, out;
};

/* from the front to `out` and on, round or as square as asked for: the widths stay the same */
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

/* An arm's and a leg's bones lead down him, and a spider's rear part to its end; the others lead up. */
bool leads_down(Bone b)
{
    return is_paired(b) || b == Bone::Abdomen;
}

/* pixels down from the upper end of a bone, of a place so far along it */
double below_top(Bone b, double along, double bone_length)
{
    return leads_down(b) ? along : bone_length - along;
}

/* The tufts of a fur stand off its skin and hang over its lower edge. `bone_at`: the bone each cross-section is on. */
template <class BoneAt> void raise_fur(Skin &skin, const Part &part, const BoneAt &bone_at)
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

/* the middle of an emblem, in percent of the bone it is on */
constexpr double ON_TRUNK = 62, ON_SLEEVE = 45;

Surface::Emblem placed(const Worn &emblem, const Figure &f, const Skeleton &skeleton)
{
    const double middle = f.kind == BodyKind::Spider ? skeleton.bone(Bone::Abdomen, Side::Right).length / 2
                          : is_sleeve(emblem.place)  ? f.body.upper_arm * ON_SLEEVE / 100
                                                     : f.body.torso * (100 - ON_TRUNK) / 100;

    return {emblem.place, emblem.drawing, middle};
}

/* does an emblem at this place lie on this stretch of a part, `share` of the way around it from the front? */
bool is_under(Place emblem, Bone bone, Side side, double share)
{
    if (bone == Bone::Abdomen) { /* a spider's back is the front of this bone */
        return share < 0.25 || share > 0.75;
    }
    switch (emblem) {
    case Place::OnChest:
        return share < 0.25 || share > 0.75;
    case Place::OnBack:
        return share > 0.25 && share < 0.75;
    default:
        return side == side_of(emblem) && share < 0.5; /* the outer half */
    }
}

/* the skin over the corners */
void add_skin(Surface &surface, const Skin &skin, const PlacedBone &bone, const Part &part, Side side)
{
    const Corners &all = skin.corners;
    const int corners = skin.around, material = (int)part.material, first = (int)surface.corners.size();
    const int piece = (int)surface.pieces.size();
    const std::optional<Tatters> tatters =
            part.torn > 0 ? std::optional<Tatters>(std::in_place, part, side, bone.length) : std::nullopt;
    /* the corners go around from the front to `out`: seen from outside that is one way on his left, the other on his
       right */
    const bool turned = dot(cross(bone.front, bone.out), bone.along) < 0;

    const std::vector<Around> around = around_ring(part.square, corners);
    const bool paired = is_paired(part.bone);

    surface.pieces.push_back({part.name, part.bone, part.side == Side::Middle ? part.side : side, part.worn_at,
                              part.hang, part.plate, part.torn > 0});
    for (size_t i = 0; i < all.size(); i++) {
        const Slice &s = skin.slices[i / (size_t)corners];
        const Around &a = around[i % (size_t)corners];
        const double up = s.ring.at / 100 * bone.length + s.beyond;
        const double front = part.shift_front + a.front * s.ring.towards(a.front);
        const double out = part.shift_out + a.out * s.ring.wide;

        surface.corners.push_back({all[i],
                                   {},
                                   paired               ? front
                                   : side == Side::Left ? -out
                                                        : out,
                                   below_top(part.bone, up, bone.length),
                                   paired ? out : front});
    }
    const auto triangle = [&](int a, int b, int c, bool gone, int emblem) {
        if (turned) {
            std::swap(b, c);
        }
        const Vec3 &p = surface.corners[(size_t)a].at;
        const Vec3 n = cross(surface.corners[(size_t)b].at - p, surface.corners[(size_t)c].at - p); /* by its size */

        if (dot(n, n) > 0) { /* the ends come to a point: half of the triangles there are none */
            for (const int k : {a, b, c}) {
                surface.corners[(size_t)k].normal += n;
            }
            if (!gone) {
                surface.triangles.push_back({{a, b, c}, material, emblem, piece});
            }
            if (!gone && tatters) { /* its inside, which is dark: the normals point away */
                surface.triangles.push_back({{a, c, b}, material, -1, piece});
            }
        }
    };

    for (int i = 0; i + 1 < (int)all.size() / corners; i++) {
        const double at = (skin.slices[(size_t)i].ring.at + skin.slices[(size_t)i + 1].ring.at) / 2;

        for (int k = 0; k < corners; k++) {
            const int a = first + i * corners + k, b = first + i * corners + (k + 1) % corners;
            const double share = (k + 0.5) / corners;
            const bool gone = tatters && tatters->gone(share, at);
            const auto emblem = std::ranges::find_if(
                    part.emblems, [&](size_t e) { return is_under(surface.emblems[e].place, part.bone, side, share); });
            const int on = emblem == part.emblems.end() ? -1 : (int)*emblem;

            triangle(a, b, b + corners, gone, on);
            triangle(a, b + corners, a + corners, gone, on);
        }
    }
    for (size_t i = (size_t)first; i < surface.corners.size(); i++) {
        surface.corners[i].normal = unit(surface.corners[i].normal);
    }
}

/* How far an outline around 0, 0 reaches into each of these directions when it goes tightly around the points and is
   nowhere hollow. */
constexpr int WAYS = 32;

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

/* of the skin of a leg, or of cloth */
struct Edge {
    Vec3 lower, upper;
};

Vec3 at_height(const Vec3 &low, const Vec3 &up, double z)
{
    return low + (up - low) * ((z - low.z) / (up.z - low.z));
}

constexpr int CLOTH_AROUND = 72; /* corners: the tip of a foot far behind him, which pushes cloth out, is narrow */
constexpr double GROUND = 0.4;   /* pixels: cloth is off the ground */

/* how far up and down a leg pushes hanging cloth: one that is between two slices pushes both of them */
double reach_of(const std::vector<Slice> &all, double length)
{
    double reach = 1.5;

    for (size_t i = 1; i < all.size(); i++) {
        reach = std::max(reach, (all[i].ring.at - all[i - 1].ring.at) / 100 * length);
    }
    return reach;
}

/* the lines down a skin: whatever hangs over it is pushed by them */
void hangs_over(std::vector<Edge> &under, const Skin &skin)
{
    const Corners &corners = skin.corners;
    const int around = skin.around;

    for (size_t i = (size_t)around; i < corners.size(); i++) {
        const Vec3 &a = corners[i - (size_t)around], &b = corners[i];

        under.push_back(a.z < b.z ? Edge{a, b} : Edge{b, a});
    }
}

/* what there is of the legs beside a slice of cloth, as seen from its middle */
std::vector<Vec3> beside(const std::vector<Edge> &legs, const Vec3 &middle, double reach)
{
    std::vector<Vec3> out;

    for (const Edge &leg : legs) {
        const Vec3 up = leg.upper - middle, low = leg.lower - middle;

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
    const auto edge = std::ranges::find(skin.slices, false, &Slice::closes) - skin.slices.begin();
    const std::vector<ClothRing> hanging(cloth.begin() + edge, cloth.end());

    cut_to_point(hanging, hips.front * CLOTH_THICK);
    for (size_t k = 0; k < (size_t)edge * around; k++) {
        skin.corners[k] = hanging.front().corners[k % around];
    }
}

/* a flap: what it hangs over pushes all of its width to the side of him it is on */
Skin flap_of(const Part &part, const PlacedBone &hips, const std::vector<Edge> &under, const Mesh &mesh)
{
    const Mesh fine = mesh_for(part, {mesh.around, 5, mesh.round_end}, hips.length);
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

/* a robe or a cloak: what it hangs over pushes it out; below the hips it trails back, in degrees */
Skin cloth_of(const Part &part, const PlacedBone &hips, const std::vector<Edge> &under, double trail, const Mesh &mesh)
{
    const Mesh fine = mesh_for(part, {CLOTH_AROUND, 5, mesh.round_end}, hips.length);
    const std::vector<Slice> all = slices(part, fine);
    const size_t around = (size_t)fine.around;
    Corners corners = corners_of(all, part, hips, fine.around);
    const double turn = part.hang == Hang::Open ? trail * std::numbers::pi / 180 : 0;
    const auto blown = [&](const Vec3 &p) {
        const double below = std::max(0.0, hips.from.z - p.z);

        return p - hips.front * (below * std::sin(turn)) + hips.along * (below * (1 - std::cos(turn)));
    };
    /* how far out the legs have pushed it higher up: from there it falls straight */
    std::vector<double> above(around, 0), hem(around, 0);
    const double reach_up = reach_of(all, hips.length);
    const size_t waist = all.size() - 1 - (part.hinged ? 0 : (size_t)fine.round_end); /* above it is only its end */

    for (Vec3 &c : corners) {
        c = blown(c);
    }
    /* from the waist down */
    for (size_t i = all.size(); i-- > 0;) {
        const Vec3 middle = blown(hips.point(all[i].ring.at) + hips.front * part.shift_front);
        Vec3 *const ring = &corners[i * around];
        std::array<double, WAYS> reach{};
        const bool end = i < (size_t)fine.round_end; /* the lower end closes under the hem */

        if (i >= waist) {
            continue;
        }
        for (const Vec3 &leg : end ? std::vector<Vec3>{} : beside(under, middle, reach_up)) {
            for (size_t w = 0; w < WAYS && (part.hang == Hang::Closed || dot(leg, hips.front) <= 0); w++) {
                reach[w] = std::max(reach[w], leg.x * ways()[w].x + leg.y * ways()[w].y + CLOTH_THICK);
            }
        }
        for (size_t k = 0; k < around; k++) {
            const Vec3 off = ring[k] - middle;
            const double rest = std::hypot(off.x, off.y);

            ring[k].z = std::max(ring[k].z, GROUND);
            if (rest <= 0) {
                continue;
            }
            const double x = off.x / rest, y = off.y / rest;
            double out = rest;

            if (end) {
                out = hem[k] * std::sin(std::numbers::pi / 2 * (double)i / fine.round_end);
            } else {
                double pushed = LONGEST;

                for (size_t w = 0; w < WAYS; w++) {
                    const double toward = x * ways()[w].x + y * ways()[w].y;

                    if (toward > 0.05) {
                        pushed = std::min(pushed, reach[w] / toward);
                    }
                }
                above[k] = std::max(above[k], pushed);
                out = std::max(rest, above[k]);
            }
            if (!end) {
                hem[k] = out;
            }
            ring[k].x = middle.x + x * out;
            ring[k].y = middle.y + y * out;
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

/* the bone `share` of the way from one to the other, which begin at the same place */
PlacedBone between(const PlacedBone &a, const PlacedBone &b, double share)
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

/* A cloak is two parts: one leans with the torso, one hangs from the hips. When he bends they open like a book, and the
   cloth between them goes around the hips in an arc. Seen here from the lower one up. */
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

Skin hinge_of(const Part &below, const Part &above, const PlacedBone &hips, const PlacedBone &torso)
{
    constexpr int STEPS = 10;
    const auto bone_at = [&](size_t i) {
        return between(hips, torso, (double)i / STEPS);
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

/* Where the things worn over a part end on it, and just beyond: it is pressed in under a boot and free above it, and what
   is between two cross-sections would cut through the boot's edge. */
std::vector<double> rims_on(const Part &part, Side side, const std::vector<Part> &all, double bone_length)
{
    constexpr double BEYOND = 0.5; /* pixels */
    const double off = BEYOND / bone_length * 100;
    std::vector<double> out;

    for (const Part &p : all) {
        if (p.bone == part.bone && covers(p, side, part, side)) {
            const double low = p.rings.front().at, high = p.rings.back().at;

            out.insert(out.end(), {low - off, low, high, high + off});
        }
    }
    return out;
}

/* a part that does not hang; `rims` as rims_on() has them */
Skin skin_of(const Part &part, const PlacedBone &bone, const Mesh &mesh, const std::vector<double> &rims = {})
{
    const Mesh fine =
            mesh_for(part, part.hinged ? Mesh{CLOTH_AROUND, mesh.between, mesh.round_end} : mesh, bone.length);
    const std::vector<Slice> all = slices(part, fine, rims);
    Skin skin{corners_of(all, part, bone, fine.around), fine.around, all};

    raise_fur(skin, part, bone);
    return skin;
}

/* Where a shoulder piece is when the arm is raised to the side: a shoulder tilts with it only so far, then it rises and
   moves in. Turned with the arm all the way, a piece would come out below, at the armpit. */
constexpr double SHOULDER_TILTS = 40;                /* degrees from hanging down */
constexpr double SHOULDER_IN = 2.5, SHOULDER_UP = 1; /* pixels, once the arm is level */

/* degrees from hanging down */
double raised_by(const PlacedBone &arm, const PlacedBone &torso)
{
    return degrees(std::acos(std::clamp(-dot(arm.along, torso.along), -1.0, 1.0)));
}

/* 0 as long as the shoulder tilts with the arm, 1 once the arm is level */
double lifted_by(double raised)
{
    return std::clamp((raised - SHOULDER_TILTS) / (90 - SHOULDER_TILTS), 0.0, 1.0);
}

/* 1 for an arm that goes twice as far to the side as to the front or the back, 0 for one that goes as far there */
double aside_by(const PlacedBone &arm, const PlacedBone &torso)
{
    const double out = dot(arm.along, torso.out), ahead = std::abs(dot(arm.along, torso.front));

    return out > ahead ? std::min(1.0, 2 * (1 - ahead / out)) : 0;
}

/* A shoulder's muscle, flesh that begins above the joint, makes the shoulder round. Behind an arm that goes to the front
   it is seen too; under one raised to the side it would come out at the armpit, so it goes into the arm, in the end as
   far below the joint as it was above. */
Part muscle_of(Part arm, double lifted)
{
    const Ring top = arm.rings.front();

    if (top.at < 0 && lifted > 0) {
        const Ring now = outline_at(arm.rings, top.at * (1 - 2 * lifted));

        std::erase_if(arm.rings, [&now](const Ring &r) { return r.at <= now.at; });
        arm.rings.insert(arm.rings.begin(), now);
        arm.shift_out *= 1 - lifted;
    }
    return arm;
}

/* It goes with the arm to the side only: when the arm goes forward or up before him, it comes out from under the piece,
   which stays on his trunk. Turned forward, the piece's upper end would come out behind him, through his cape. */
PlacedBone on_shoulder(const PlacedBone &arm, const PlacedBone &torso)
{
    const double raised = raised_by(arm, torso), aside = aside_by(arm, torso), lifted = lifted_by(raised) * aside;
    const Vec3 down = torso.along * -1, forward = cross(down, torso.out);
    PlacedBone piece = arm;

    piece.along = down;
    piece.front = torso.front;
    piece.out = torso.out;
    for (Vec3 *v : {&piece.along, &piece.out}) {
        *v = turned(*v, forward, std::min(raised * aside, SHOULDER_TILTS));
    }
    piece.from += torso.out * (-SHOULDER_IN * lifted) + torso.along * (SHOULDER_UP * lifted);
    return piece;
}

/* a part on one of his two sides that does not hang, before it is part of the surface */
struct Dressed {
    const Part *part;
    Side side;
    PlacedBone bone;
    Skin skin;
    bool lifted; /* a shoulder piece whose arm goes out of it upwards */
};

/* what this part covers of the others is pressed in, the deeper the more layers are between */
void press_under(std::vector<Dressed> &all, const Part &outer, Side side, const PlacedBone &bone)
{
    for (Dressed &inner : all) {
        if (covers(outer, side, *inner.part, inner.side)) {
            press_in(inner.skin.corners, outer, bone, pressed_by(outer, *inner.part));
        }
    }
}

/* the same under the arc of cloth between the halves of a cloak, where the hips' bone and the torso's leave a wedge */
void press_under_hinge(std::vector<Dressed> &all, const Part &below, const Part &above, const Skeleton &skeleton)
{
    const PlacedBone &hips = skeleton.bone(Bone::Hips, Side::Right), &torso = skeleton.bone(Bone::Torso, Side::Right);

    for (Dressed &inner : all) {
        const Part &p = *inner.part;
        const bool his_seat = above.hang == Hang::Closed && p.bone == Bone::Hips && p.worn_at == Place::Body;

        if (!his_seat && !covers(above, Side::Middle, p, inner.side)) {
            continue;
        }
        const double by = pressed_by(above, *inner.part);

        for (Vec3 &c : inner.skin.corners) {
            const Vec3 d = c - hips.from;
            double low = 0, high = 1;

            if (dot(d, hips.along) <= 0 || dot(d, torso.along) >= 0) {
                continue;
            }
            for (int i = 0; i < 12; i++) { /* the way between the two bones on whose plane it lies */
                const double middle = (low + high) / 2;

                (dot(d, between(hips, torso, middle).along) > 0 ? low : high) = middle;
            }
            const HingeRing at = hinge_ring(below, above, low);

            c = pressed_in(c, between(hips, torso, low), at.part, at.ring, by);
        }
    }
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

std::optional<Ring> whole_outline_at(const Part &part, double at, double length)
{
    const Ring &low = part.rings.front(), &high = part.rings.back();
    const bool above = at > high.at;
    const double beyond = std::max(low.at - at, at - high.at) / 100 * length;
    const double end = above ? part.round_end : part.round_start;

    if (beyond <= 0) {
        return outline_at(part.rings, at);
    }
    if (beyond >= end) {
        return std::nullopt;
    }
    Ring r = (above ? high : low).shrunk(std::sqrt(1 - beyond / end * (beyond / end)));

    r.at = at;
    return r;
}

int Surface::Emblem::material_at(double aside, double down, int cloth) const
{
    const auto columns = (double)drawing.rows.front().size();
    const double square = drawing.wide / columns; /* pixels to a side */
    /* his right is on the left for who looks at his chest; so is his front, at his left sleeve */
    const bool turned = place == Place::OnChest || place == Place::OnLeftSleeve;
    const double x = ((turned ? -aside : aside) - drawing.aside) / square + columns / 2;
    const double y = (down - middle + drawing.up) / square + (double)drawing.rows.size() / 2;

    if (!(x >= 0 && x < columns && y >= 0 && y < (double)drawing.rows.size())) {
        return cloth;
    }
    const char c = drawing.rows[(size_t)y][(size_t)x];

    return c == '.' ? cloth : (int)drawing.materials[(size_t)(c - '1')];
}

void add_part(Surface &surface, const Part &part, const PlacedBone &bone, const Mesh &mesh)
{
    add_skin(surface, skin_of(part, bone, mesh), bone, part, part.side);
}

namespace {

/* A robe that covers his trunk too goes on from the hips to there, around his seat, when he bends. */
struct Robe {
    const Part *below;
    Part whole; /* as it was: by its length go the holes of one in tatters */
    Part above; /* its upper end, as it is on the trunk */
    Skin hinge;
};

/* a cloak of two halves, which end at the waist, and the cloth between them */
struct Cloak {
    const Part *below, *above;
    Skin hinge, upper;
};

/* is this part of an arm? The pieces on a shoulder are not: they stay on the trunk. */
bool of_arm(const Part &p)
{
    return is_arm(p.bone) && !(p.bone == Bone::UpperArm && p.worn_at == Place::Shoulders);
}

/* the lines along a skin, from one cross-section to the next */
void lines_along(Arm &arm, const Skin &skin)
{
    const auto around = (size_t)skin.around;

    for (size_t i = around; i < skin.corners.size(); i++) {
        arm.push_back({skin.corners[i - around], skin.corners[i]});
    }
}

/* all of a cloak, as one cloth, over his hips and behind his arms; `lower` is the skin of its lower half */
void lay_on_him(Cloak &cloak, Skin &lower, const std::vector<Arm> &arms, const PlacedBone &hips,
                const PlacedBone &torso)
{
    const auto last = (double)(cloak.hinge.slices.size() - 1);
    std::vector<ClothRing> rings;

    cloth_rings(rings, lower, [&](size_t) { return hips; });
    cloth_rings(rings, cloak.hinge, [&](size_t i) { return between(hips, torso, (double)i / last); });
    cloth_rings(rings, cloak.upper, [&](size_t) { return torso; });
    slant_to_hips(rings, lower.slices.size() - 1);
    lie_over(rings, arms);
}

} // namespace

Surface figure_surface(const Figure &whole, const Pose &pose, const Mesh &mesh, const ArmTurns &arm_turns)
{
    const bool spider = whole.kind == BodyKind::Spider;
    Figure figure = as_seen(pose.in_irons ? disarmed(whole) : whole);
    Skeleton skeleton = spider ? place_spider(figure.spider, pose) : place_bones(figure.body, pose);
    std::vector<Edge> under;
    std::vector<Cloak> cloaks;
    std::vector<Robe> robes;
    std::vector<Arm> arms(2); /* right and left */
    Surface s;

    if (pose.in_irons) {
        put_in_irons(figure);
    }
    if (!spider) {
        clear_arms(skeleton, figure, arm_turns);
        turn_edges(skeleton, figure);
        clear_weapons(skeleton, figure);
    }
    s.materials = figure.materials;
    const PlacedBone &hips = skeleton.bone(Bone::Hips, Side::Right), &torso = skeleton.bone(Bone::Torso, Side::Right);

    for (size_t i = 0; i < figure.parts.size(); i++) {
        Part &below = figure.parts[i];

        if (Part *const above = upper_half(figure.parts, below)) {
            end_at_waist(below);
            end_at_waist(*above);
            cloaks.push_back({&below, above, hinge_of(below, *above, hips, torso), {}});
        }
        if (const Part *const trunk = trunk_in(figure.parts, below)) {
            const Part was = below;

            end_at_waist(below);
            const Part end = end_on_trunk(below);
            Skin hinge = hinge_of(below, end, hips, torso);

            hinge.slices.push_back({outline_at(trunk->rings, 0)}); /* and in to him */
            for (const Vec3 &c : corners_of({hinge.slices.back()}, *trunk, torso, hinge.around)) {
                hinge.corners.push_back(c);
            }
            robes.push_back({&below, was, end, hinge});
        }
    }
    for (const Worn &w : figure.worn) {
        s.emblems.push_back(placed(w, figure, skeleton));
    }
    std::vector<Dressed> dressed;
    Skeleton shoulders = skeleton; /* its upper arms are where the shoulder pieces are */

    if (!spider) {
        for (const Side side : {Side::Right, Side::Left}) {
            PlacedBone &piece = shoulders.bone(Bone::UpperArm, side);

            piece = on_shoulder(piece, skeleton.bone(Bone::Torso, side));
        }
        clear_shoulders(shoulders, figure);
    }
    for (const Part &p : figure.parts) {
        for (const Side side : {Side::Right, Side::Left}) {
            if (p.hang != Hang::No || !is_on(p, side) ||
                (p.bone == Bone::Spit && skeleton.bone(p.bone, side).length <= 0)) {
                continue;
            }
            const PlacedBone &itself = skeleton.bone(p.bone, side), &trunk = skeleton.bone(Bone::Torso, side);
            const bool arm = p.bone == Bone::UpperArm, flesh = arm && p.worn_at == Place::Body;
            const bool piece = arm && p.worn_at == Place::Shoulders;
            const bool lifted = piece && raised_by(itself, trunk) > SHOULDER_TILTS;
            const PlacedBone &bone = piece ? shoulders.bone(p.bone, side) : itself;

            dressed.push_back(
                    {&p, side, bone,
                     skin_of(flesh ? muscle_of(p, lifted_by(raised_by(itself, trunk)) * aside_by(itself, trunk)) : p,
                             bone, mesh,
                             p.torn > 0 ? std::vector<double>{} : rims_on(p, side, figure.parts, bone.length)),
                     lifted});
        }
    }
    if (!spider) {
        for (const Dressed &d : dressed) {
            if (!d.lifted) {
                press_under(dressed, *d.part, d.side, d.bone);
            }
        }
        for (const Part &p : figure.parts) {
            if (p.hang != Hang::No) {
                press_under(dressed, p, Side::Middle, skeleton.bone(p.bone, Side::Right));
            }
        }
        for (const Cloak &c : cloaks) {
            press_under_hinge(dressed, *c.below, *c.above, skeleton);
        }
        for (const Robe &r : robes) {
            press_under_hinge(dressed, *r.below, r.above, skeleton);
        }
    }
    for (Dressed &d : dressed) {
        if (d.part->worn_at == Place::Hair || d.part->worn_at == Place::Beard) {
            lay_on_trunk(d.skin.corners, (size_t)d.skin.around, *d.part, figure, skeleton);
        }
        if (const auto cloak = std::ranges::find(cloaks, d.part, &Cloak::above); cloak != cloaks.end()) {
            cloak->upper = d.skin; /* it waits for its lower half */
            continue;
        }
        add_skin(s, d.skin, d.bone, *d.part, d.side);
        if (of_arm(*d.part)) {
            lines_along(arms[d.side == Side::Left ? 1 : 0], d.skin);
        }
        if (is_leg(d.part->bone)) {
            hangs_over(under, d.skin);
        }
    }
    /* cloth: what is farther out over the rest, a cloak over all the others; the points of a skirt under the skirt */
    std::vector<const Part *> cloth;

    for (const Part &p : figure.parts) {
        if (p.hang != Hang::No) {
            cloth.push_back(&p);
        }
    }
    const auto order = [](const Part *p) {
        return std::tuple(layer_of(*p), p->hang != Hang::Flap, p->hang);
    };

    std::ranges::stable_sort(cloth, {}, order);
    for (size_t i = 0; i < cloth.size();) {
        const auto now = order(cloth[i]);
        std::vector<Edge> more;

        for (; i < cloth.size() && order(cloth[i]) == now; i++) {
            const Part &p = *cloth[i];
            Skin skin =
                    p.hang == Hang::Flap ? flap_of(p, hips, under, mesh) : cloth_of(p, hips, under, pose.cape, mesh);
            const auto cloak = std::ranges::find(cloaks, &p, &Cloak::below);
            const auto robe = std::ranges::find(robes, &p, &Robe::below);
            Part seam = p; /* the cloth around his seat is never in tatters */

            seam.torn = 0;
            if (cloak != cloaks.end()) {
                lay_on_him(*cloak, skin, arms, hips, torso);
                add_skin(s, cloak->hinge, hips, seam, Side::Middle);
                add_skin(s, cloak->upper, torso, *cloak->above, Side::Right); /* as all that does not hang */
            }
            if (robe != robes.end()) {
                add_skin(s, robe->hinge, hips, seam, Side::Middle);
            }
            add_skin(s, skin, hips, robe != robes.end() ? robe->whole : p, Side::Middle);
            hangs_over(more, skin);
        }
        under.insert(under.end(), more.begin(), more.end());
    }
    return s;
}
