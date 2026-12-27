/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Fur: tufts that stand off a part and hang over its lower edge, and the pointed lower edge of a cloak. */
#include "figures_test.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>
#include <string>
#include <vector>

#include "draw/picture.h"
#include "figure/cloak.h"
#include "figure/fur.h"
#include "figure/skeleton.h"
#include "figure/surface.h"

namespace {

/* a round outline, its first corner in front */
std::vector<Vec3> circle(double radius, int corners = 96)
{
    std::vector<Vec3> out;

    for (int k = 0; k < corners; k++) {
        const double a = 2 * std::numbers::pi * k / corners;

        out.push_back({radius * std::cos(a), radius * std::sin(a), 0});
    }
    return out;
}

constexpr size_t AROUND = 96;
constexpr size_t SIDE = AROUND / 4, BEHIND = AROUND / 2;
constexpr double WIDE = 7; /* pixels from the middle of a trunk to its side */

} // namespace

TEST_CASE("tufts stand off a part by at most a few pixels, and on average not at all")
{
    for (const double radius : {5.0, WIDE, 10.0}) {
        const Pelt pelt(circle(radius));
        double sum = 0, least = 0, most = 0;
        int count = 0;

        CAPTURE(radius);
        for (size_t k = 0; k < AROUND; k++) {
            for (double down = 0; down < 60; down += 0.25, count++) {
                const double h = pelt.height(k, down);

                sum += h;
                least = std::min(least, h);
                most = std::max(most, h);
            }
        }
        CHECK(std::abs(sum / count) < 0.2);
        CHECK(least > -0.6);
        CHECK(most > 1);
        CHECK(most < 2.5);
    }
}

TEST_CASE("a tuft lies downwards: it rises little by little to its tip, and there the next one begins under it")
{
    const Pelt pelt(circle(WIDE));
    int drops = 0;

    for (size_t k = 0; k < AROUND; k++) {
        for (double down = 0; down < 60; down += 0.1) {
            const double step = pelt.height(k, down + 0.1) - pelt.height(k, down);

            CHECK(step < 0.1);
            drops += step < -0.1;
        }
    }
    CHECK(drops > (int)AROUND * 60 / 12); /* every 8 pixels or so */
    CHECK(drops < (int)AROUND * 60 / 5);
}

TEST_CASE("the tips of a fur make no band around him")
{
    const Pelt pelt(circle(WIDE));

    for (double down = 0; down < 60; down += 0.5) {
        double sum = 0;

        for (size_t k = 0; k < AROUND; k++) {
            sum += pelt.height(k, down) / (double)AROUND;
        }
        CAPTURE(down);
        CHECK(std::abs(sum) < 0.45);
    }
}

TEST_CASE("the lower edge is ragged: long and short teeth by turns, a long one in the middle behind him")
{
    for (const double radius : {5.0, 6.0, WIDE, 8.0, 9.0, 10.0}) {
        const Pelt pelt(circle(radius));
        std::vector<double> tips;

        CAPTURE(radius);
        for (size_t k = 0; k < AROUND; k++) {
            const double before = pelt.hangs((k + AROUND - 1) % AROUND), here = pelt.hangs(k),
                         after = pelt.hangs((k + 1) % AROUND);

            CHECK(here >= -1.5);
            CHECK(here <= 4);
            if (here > before && here >= after) {
                tips.push_back(here);
            }
        }
        REQUIRE(tips.size() >= 6);
        CHECK(std::ranges::count_if(tips, [](double t) { return t > 1.2; }) >= (long)tips.size() / 3);
        const double behind = pelt.hangs(AROUND / 2);

        CHECK(behind > 1.4);
        CHECK(behind >= pelt.hangs(AROUND / 2 - 1));
        CHECK(behind >= pelt.hangs(AROUND / 2 + 1));
    }
}

TEST_CASE("the teeth go on where the outline ends")
{
    constexpr int FINE = 960;

    for (const double radius : {5.0, 6.0, WIDE, 8.0, 9.0, 10.0}) {
        const Pelt pelt(circle(radius, FINE));

        CAPTURE(radius);
        for (size_t k = 0; k < FINE; k++) {
            CHECK(std::abs(pelt.hangs((k + 1) % FINE) - pelt.hangs(k)) < 0.7);
        }
    }
}

TEST_CASE("a thin part has shorter fur")
{
    const Pelt arm(circle(2)), trunk(circle(8));
    double of_arm = 0, of_trunk = 0, arm_hangs = 0, trunk_hangs = 0;

    for (size_t k = 0; k < AROUND; k++) {
        for (double down = 0; down < 60; down += 0.25) {
            of_arm = std::max(of_arm, arm.height(k, down));
            of_trunk = std::max(of_trunk, trunk.height(k, down));
        }
        arm_hangs = std::max(arm_hangs, arm.hangs(k));
        trunk_hangs = std::max(trunk_hangs, trunk.hangs(k));
    }
    CHECK(of_arm < 0.6 * of_trunk);
    CHECK(arm_hangs < 0.6 * trunk_hangs);
    CHECK(of_arm > 0.3);
}

TEST_CASE("a flat strip is as ragged as a round part of its width")
{
    std::vector<Vec3> flat = circle(4);

    for (Vec3 &c : flat) {
        c.x *= 0.1;
    }
    const Pelt strip(flat), tube(circle(4));
    double of_strip = -9, of_tube = -9, most = -9, least = 9;

    for (size_t k = 0; k < AROUND; k++) {
        const double seen =
                std::max(strip.hangs(k), strip.hangs((BEHIND + AROUND - k) % AROUND)); /* one side or the other */

        most = std::max(most, seen);
        least = std::min(least, seen);
        of_strip = std::max(of_strip, strip.hangs(k));
        of_tube = std::max(of_tube, tube.hangs(k));
    }
    CHECK(of_strip > 1.5);
    CHECK(of_tube > 1.5);
    CHECK_MESSAGE(least < -1, "its two sides do not fill each other's gaps");
    CHECK(most > 1.5);
}

TEST_CASE("an outline without any width has fur too, and no mistake in it")
{
    const Pelt none(std::vector<Vec3>(8));

    for (size_t k = 0; k < 8; k++) {
        CHECK(none.height(k, 3) == 0);
        CHECK(none.hangs(k) == 0);
    }
}

TEST_CASE("the light shows tufts of many shades, darker at their roots")
{
    std::set<double> shades;
    double darkest = 0, brightest = 0;

    for (double round = 0; round < 40; round += 0.5) {
        for (double down = 0; down < 40; down += 0.5) {
            const double m = fur_mark(round, down);

            shades.insert(m);
            darkest = std::min(darkest, m);
            brightest = std::max(brightest, m);
        }
    }
    CHECK(shades.size() > 50);
    CHECK(darkest >= -1);
    CHECK(darkest < -0.5);
    CHECK(brightest > 0.2);
    CHECK(brightest <= 1);
}

namespace {

/* hanging cloth: straight down for `LENGTH` pixels, a corner of it wherever `outline` has one */
struct Hanging {
    std::vector<std::vector<Vec3>> rings; /* the lowest first */

    explicit Hanging(double length, int count)
    {
        for (int i = 0; i < count; i++) {
            rings.push_back({});
            for (const Vec3 &c : circle(WIDE)) {
                rings.back().push_back({c.x, c.y, length * i / (count - 1)});
            }
        }
    }
    void cut()
    {
        std::vector<ClothRing> cloth;

        for (std::vector<Vec3> &r : rings) {
            cloth.push_back({r.data(), r.size(), {}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}});
        }
        cut_to_point(cloth, {0.5, 0, 0});
    }
};

} // namespace

TEST_CASE("a pointed cloak is longest in the middle behind him and gets shorter evenly to both sides")
{
    Hanging h(20, 41);

    h.cut();
    const std::vector<Vec3> &edge = h.rings.front();

    CHECK(edge[BEHIND].z == doctest::Approx(-5));
    CHECK(edge[SIDE].z == doctest::Approx(8));
    CHECK(edge[AROUND - SIDE].z == doctest::Approx(8));
    for (size_t k = SIDE; k < BEHIND; k++) {
        CHECK(edge[k + 1].z < edge[k].z);
        CHECK(edge[AROUND - k].z == doctest::Approx(edge[k].z));
    }
}

TEST_CASE("a pointed cloak is whole: its lines stay where they were, in their order, and its upper end does not move")
{
    const Hanging was(20, 41);
    Hanging h = was;

    h.cut();
    for (size_t k = SIDE; k <= AROUND - SIDE; k++) {
        CHECK(length(h.rings.back()[k] - was.rings.back()[k]) == 0);
        for (size_t i = 0; i < h.rings.size(); i++) {
            CHECK(h.rings[i][k].x == doctest::Approx(was.rings[i][k].x));
            CHECK(h.rings[i][k].y == doctest::Approx(was.rings[i][k].y));
            if (i > 0) {
                CHECK(h.rings[i][k].z > h.rings[i - 1][k].z);
            }
        }
    }
}

TEST_CASE("the inner side of a pointed cloak lies against its outer one at the edge and is free at half its height")
{
    const Hanging was(20, 41);
    Hanging h = was;

    h.cut();
    for (size_t k = 0; k < SIDE; k++) {
        const Vec3 between = h.rings[0][k] - h.rings[0][BEHIND - k];

        CHECK(between.x == doctest::Approx(0.5));
        CHECK(std::abs(between.y) < 1e-9);
        CHECK(std::abs(between.z) < 1e-9);
        CHECK(h.rings[21][k].x == doctest::Approx(was.rings[21][k].x));
        CHECK(h.rings.back()[k].x == was.rings.back()[k].x);
        CHECK_MESSAGE(h.rings[10][k].x < was.rings[10][k].x - 0.2 * was.rings[10][k].x,
                      "between them it is on its way");
        CHECK(h.rings[0][(AROUND - k) % AROUND].x == doctest::Approx(h.rings[0][k].x)); /* on the other side too */
    }
}

TEST_CASE("a cloak shorter than what is cut off keeps a little, and one of no length at all is no mistake")
{
    Hanging little(4, 9);

    little.cut();
    CHECK(little.rings.front()[SIDE].z == doctest::Approx(4 - 0.4));
    CHECK(little.rings.front()[BEHIND].z == doctest::Approx(-5));
    Hanging none(0, 3);

    none.cut();
    for (const Vec3 &c : none.rings.front()) {
        CHECK(c.z == 0);
    }
}

namespace {

Part tube(const std::string &name, Bone bone, Side side, double radius)
{
    Part p;

    p.name = name;
    p.bone = bone;
    p.side = side;
    p.rings = {{0, radius, radius, radius}, {100, radius, radius, radius}};
    return p;
}

/* somebody in these parts, all at one place; his fur is the second material */
Figure wearing(std::vector<Part> parts, Place place = Place::Back)
{
    for (Part &p : parts) {
        p.place = place;
        p.material = 1;
    }
    Figure f = plain_figure(parts);

    f.worn = {{place, "Fur", {}, {}}};
    f.materials[1].pattern = Pattern::Fur;
    f.materials[1].marked = 30;
    return f;
}

Figure without_fur(Figure f)
{
    f.materials[1].pattern = Pattern::Plain;
    return f;
}

std::vector<Part> cloak(bool pointed = false)
{
    Part upper = tube("Cape", Bone::Torso, Side::Middle, 1), lower = tube("Cape below", Bone::Hips, Side::Middle, 1);

    upper.rings = {{0, 7, 0, 4.5}, {100, 5, 0, 3}};
    lower.rings = {{-110, 7, 0, 5}, {0, 7, 0, 4.5}};
    lower.hang = Hang::Open;
    lower.pointed = pointed;
    return {upper, lower};
}

/* the corners of the triangles of the parts with this name */
std::vector<Vec3> places(const Surface &s, const std::string &name)
{
    std::vector<Vec3> out;

    for (const Surface::Triangle &t : s.triangles) {
        for (const int c : t.corners) {
            if (s.pieces[(size_t)t.piece].name == name) {
                out.push_back(s.corners[(size_t)c].at);
            }
        }
    }
    return out;
}

/* the least and the most of these along one way */
struct Reach {
    double least = 1e9, most = -1e9;
};

Reach reach(const std::vector<Vec3> &places, double Vec3::*way)
{
    Reach r;

    for (const Vec3 &p : places) {
        r.least = std::min(r.least, p.*way);
        r.most = std::max(r.most, p.*way);
    }
    return r;
}

} // namespace

TEST_CASE("a part of fur is ragged at its lower edge, up or down as its bone leads, and nowhere much wider than it was")
{
    const struct {
        Bone bone;
        Side side;
        bool lower_edge_first; /* its place 0 is its upper end otherwise */
    } bones[] = {{Bone::Torso, Side::Middle, true},
                 {Bone::Shin, Side::Right, false},
                 {Bone::Shin, Side::Left, false},
                 {Bone::Forearm, Side::Right, false},
                 {Bone::Forearm, Side::Left, false}};

    for (const auto &b : bones) {
        const Figure f = wearing({tube("Fur", b.bone, b.side, 4)});
        const Surface with = figure_surface(f, {}), plain = figure_surface(without_fur(f), {});
        const Reach up = reach(places(with, "Fur"), &Vec3::z), was = reach(places(plain, "Fur"), &Vec3::z);
        const Reach out = reach(places(with, "Fur"), &Vec3::y), out_was = reach(places(plain, "Fur"), &Vec3::y);

        CAPTURE(BONE_NAMES[(int)b.bone]);
        CHECK(up.least < was.least - 1.7); /* it is cut 1.5 pixels up between the teeth */
        CHECK(up.least > was.least - 4.5);
        CHECK(up.most == doctest::Approx(was.most));
        CHECK(out.most > out_was.most + 0.3);
        const PlacedBone at = place_bones(f.body, {}).bone(b.bone, b.side);
        double off = 0;

        for (const Vec3 &c : places(with, "Fur")) { /* from the middle of the bone */
            off = std::max(off, std::hypot(dot(c - at.from, at.front), dot(c - at.from, at.out)));
        }
        CHECK_MESSAGE(off > 5, "outwards, not inwards");
        CHECK(out.most < out_was.most + 2.5);
        CHECK(out.least < out_was.least - 0.3);
        CHECK(out.least > out_was.least - 2.5);
    }
}

TEST_CASE("his own skin has tufts where it is fur, but no edge that hangs")
{
    Figure f = plain_figure({tube("Trunk", Bone::Torso, Side::Middle, 5)});

    f.materials[0].pattern = Pattern::Fur;
    const Surface s = figure_surface(f, {});
    const Reach up = reach(places(s, "Trunk"), &Vec3::z), out = reach(places(s, "Trunk"), &Vec3::y);
    const PlacedBone torso = place_bones(f.body, {}).bone(Bone::Torso, Side::Right);

    CHECK(up.least == doctest::Approx(torso.from.z));
    CHECK(out.most > 5.3);
}

TEST_CASE("fur moves with him: each tuft is the same however he stands")
{
    const Figure f = wearing({tube("Fur", Bone::Shin, Side::Right, 3)});
    Pose step;

    step.right_leg = 40;
    step.right_knee = 70;
    const Surface still = figure_surface(f, {}), moved = figure_surface(f, step);
    const PlacedBone a = place_bones(f.body, {}).bone(Bone::Shin, Side::Right),
                     b = place_bones(f.body, step).bone(Bone::Shin, Side::Right);

    REQUIRE(still.corners.size() == moved.corners.size());
    for (size_t i = 0; i < still.corners.size(); i++) {
        const Vec3 p = still.corners[i].at - a.from, q = moved.corners[i].at - b.from;

        CHECK(dot(p, a.along) == doctest::Approx(dot(q, b.along)));
        CHECK(dot(p, a.front) == doctest::Approx(dot(q, b.front)));
        CHECK(dot(p, a.out) == doctest::Approx(dot(q, b.out)));
    }
}

TEST_CASE("the halves of a fur cloak meet at the waist, tuft by tuft, however he bends")
{
    const Figure f = wearing(cloak(true));

    for (const double lean : {0.0, 30.0, 70.0}) {
        Pose p;

        p.lean = lean;
        const Surface s = figure_surface(f, p);
        /* what is between the halves is first, then the upper one, then the lower one; each from its lower end up */
        const size_t seam_rings = 11, all = s.corners.size();
        double lower = 0, upper = 0;

        CAPTURE(lean);
        REQUIRE(s.pieces.size() == 3);
        for (size_t k = 0; k < AROUND; k++) {
            lower = std::max(lower, length(s.corners[k].at - s.corners[all - AROUND + k].at));
            upper = std::max(
                    upper, length(s.corners[(seam_rings - 1) * AROUND + k].at - s.corners[seam_rings * AROUND + k].at));
        }
        CHECK(lower < 0.1);
        CHECK(upper < 0.1);
    }
}

TEST_CASE("a pointed fur cloak hangs lowest behind him, and never goes into the ground")
{
    const Surface straight = figure_surface(wearing(cloak(false)), {}),
                  pointed = figure_surface(wearing(cloak(true)), {});
    const auto edge = [](const Surface &s, double from,
                         double to) { /* the lowest of it, so far to the side */
                                      double low = 1e9;

                                      for (const Vec3 &p : places(s, "Cape below")) {
                                          low = std::abs(p.y) >= from && std::abs(p.y) <= to ? std::min(low, p.z) : low;
                                      }
                                      return low;
    };

    CHECK(edge(pointed, 0, 1) < edge(straight, 0, 1) - 2);
    CHECK(edge(pointed, 6, 9) > edge(straight, 6, 9) + 3);
    const Surface plain = figure_surface(without_fur(wearing(cloak(false))), {}),
                  plain_pointed = figure_surface(without_fur(wearing(cloak(true))), {});

    CHECK_MESSAGE(edge(plain_pointed, 4.5, 9) > edge(plain, 4.5, 9) + 0.5, "nothing closes it where it was before");
    Figure longer = wearing(cloak(true));

    longer.parts[1].rings[0].at = -170;
    CHECK(edge(figure_surface(longer, {}), 0, 9) > 0);
}

TEST_CASE("the teeth are at the very edge of a part, whether its end is flat or round")
{
    for (const Bone bone : {Bone::Torso, Bone::Shin}) {
        for (const double round : {0.0, 3.0}) {
            Part p = tube("Fur", bone, bone == Bone::Torso ? Side::Middle : Side::Right, 4);

            p.round_start = p.round_end = round;
            const Figure f = wearing({p});
            const Surface s = figure_surface(f, {});
            const PlacedBone at = place_bones(f.body, {}).bone(bone, Side::Right);
            const double edge = std::min(at.from.z, at.point(100).z);
            const Vec3 middle = at.point(bone == Bone::Torso ? 0 : 100);
            double highest = 0;

            CAPTURE(BONE_NAMES[(int)bone]);
            CAPTURE(round);
            for (const Vec3 &c : places(s, "Fur")) { /* beside the bone, below the edge: only a tooth goes there */
                if (std::hypot(c.x - middle.x, c.y - middle.y) > 3.6) {
                    highest = std::max(highest, edge - c.z);
                }
            }
            CHECK(highest > 1.7);
        }
    }
}

TEST_CASE("a part of fur is made of corners close enough to show a tuft")
{
    const Surface s = figure_surface(wearing({tube("Fur", Bone::Torso, Side::Middle, 5)}), {});

    for (const Surface::Triangle &t : s.triangles) {
        const Vec3 &a = s.corners[(size_t)t.corners[0]].at, &b = s.corners[(size_t)t.corners[1]].at;

        if (std::abs(a.z - b.z) < 0.2 && std::hypot(a.x, a.y) > 4 && std::hypot(b.x, b.y) > 4) {
            const double turn = std::remainder(std::atan2(a.y, a.x) - std::atan2(b.y, b.x), 2 * std::numbers::pi);

            CHECK(std::abs(turn) * 5 < 1); /* pixels around it; how far a tuft stands off does not count */
        }
    }
}

TEST_CASE("the light on a fur has its tufts, the more the stronger it is")
{
    Figure f = wearing({tube("Fur", Bone::Torso, Side::Middle, 6)});
    const auto shades = [&f](double strength) {
        std::set<int> seen;

        f.materials[1].marked = strength;
        const Picture p = draw_figure(f, {}, 0);

        for (int y = 0; y < PICTURE_SIZE; y++) {
            for (int x = 0; x < PICTURE_SIZE; x++) {
                if (p.at(x, y)[3] == 255) {
                    seen.insert(p.at(x, y)[1]);
                }
            }
        }
        return seen.empty() ? 0 : *seen.rbegin() - *seen.begin();
    };

    f.materials[1].ambient = 60; /* the light alone, whatever its tufts' shape */
    f.materials[1].diffuse = f.materials[1].shine = 0;
    CHECK(shades(0) <= 125); /* only pixels it covers a part of are darker */
    CHECK(shades(60) > shades(0));
}
