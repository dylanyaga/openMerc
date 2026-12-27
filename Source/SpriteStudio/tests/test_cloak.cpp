/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The cloth of a cloak: how it comes down from the shoulders over what pushes it out. */
#include "figures_test.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <vector>

#include "figure/cloak.h"
#include "figure/skeleton.h"
#include "figure/surface.h"

namespace {

constexpr double APART = 0.5;           /* pixels from one cross-section to the next */
constexpr size_t WAIST = 40, TOP = 100; /* cross-sections: 20 pixels hang from the waist, 30 are above it */
constexpr double DEEP = 4, WIDE = 6;    /* pixels from the middle to the front and the back, and to a side */

/* corners of a cross-section: before him, to one side, behind him, to the other side */
enum Corner {
    FRONT,
    RIGHT,
    BACK,
    LEFT,
    CORNERS
};

/* a tube of cloth, all of it straight but for what `push` does to a corner: pixels it is farther out */
struct Tube {
    std::vector<std::array<Vec3, CORNERS>> corners;

    template <class Push> explicit Tube(const Push &push)
    {
        for (size_t i = 0; i <= TOP; i++) {
            const double up = (double)i * APART;
            const auto out = [&](Corner c) {
                return push(c, up - (double)WAIST * APART);
            };

            corners.push_back({Vec3{DEEP + out(FRONT), 0, up}, Vec3{0, WIDE + out(RIGHT), up},
                               Vec3{-DEEP - out(BACK), 0, up}, Vec3{0, -WIDE - out(LEFT), up}});
        }
    }
    void slant()
    {
        std::vector<ClothRing> all;

        for (std::array<Vec3, CORNERS> &ring : corners) {
            all.push_back({ring.data(), ring.size(), {}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}});
        }
        slant_to_hips(all, WAIST);
    }
    /* pixels from the middle, `up` above the waist */
    double out(Corner c, double up) const
    {
        const Vec3 &v = corners[(size_t)std::lround(up / APART) + WAIST][c];

        return std::hypot(v.x, v.y);
    }
};

/* how far the farthest of these corners is from where it was */
double moved(const Tube &t, const Tube &was, std::initializer_list<Corner> which = {FRONT, RIGHT, BACK, LEFT})
{
    double most = 0;

    for (size_t i = 0; i <= TOP; i++) {
        for (const Corner c : which) {
            most = std::max(most, length(t.corners[i][c] - was.corners[i][c]));
        }
    }
    return most;
}

/* legs that push it out by `by` from so far under the waist down */
auto shelf(double by, double under)
{
    return [=](Corner, double up) {
        return up <= -under ? by : 0.0;
    };
}

/* the farthest it goes out while it falls a pixel, from the shoulders down to so far under the waist */
double steepest(const Tube &t, Corner c, double under)
{
    double most = 0;

    for (double up = 25; up > -under; up -= APART) {
        most = std::max(most, (t.out(c, up - APART) - t.out(c, up)) / APART);
    }
    return most;
}

} // namespace

TEST_CASE("cloth that nothing pushes out under the waist, or only little by little, stays as it is")
{
    for (const auto &push : {std::pair(0.0, 0.0), std::pair(0.3, 0.0), std::pair(0.0, 0.3)}) {
        Tube t([&](Corner, double up) { return push.first * std::max(0.0, -up) - push.second * std::max(0.0, up); });
        const Tube was = t;

        t.slant();
        CHECK(moved(t, was) == 0);
    }
}

TEST_CASE("over a shelf under the waist the cloth comes down at a slant, to the sides and behind him")
{
    for (const double by : {2.0, 3.0, 5.0}) {
        for (const double under : {0.5, 2.0, 4.0}) {
            CAPTURE(by);
            CAPTURE(under);
            Tube t(shelf(by, under));
            const Tube was = t;

            CHECK(steepest(t, BACK, under + 1) > 1); /* a shelf it was */
            t.slant();
            for (const Corner c : {RIGHT, BACK, LEFT}) {
                CHECK(steepest(t, c, under + 1) < 0.5);
                for (size_t i = 0; i <= TOP; i++) { /* it is only ever moved out, and only level */
                    const double up = ((double)i - (double)WAIST) * APART;

                    CHECK(t.out(c, up) >= was.out(c, up) - 1e-9);
                    CHECK(t.corners[i][c].z == was.corners[i][c].z);
                }
                CHECK(t.out(c, -under) == doctest::Approx(was.out(c, -under))); /* the legs' own place */
                CHECK(t.out(c, -15) == was.out(c, -15));
                CHECK_MESSAGE(t.out(c, 25) == was.out(c, 25), "the shoulders");
            }
        }
    }
}

TEST_CASE("what is before him does not follow, nor does cloth over a push far under the waist")
{
    Tube t(shelf(3, 1));
    const Tube was = t;

    t.slant();
    CHECK(moved(t, was, {FRONT}) == 0);
    CHECK(moved(t, was) > 2);
    Tube low(shelf(3, 6));
    const Tube low_was = low;

    low.slant();
    CHECK(moved(low, low_was) == 0);
}

TEST_CASE("a push that is not farther out than the slant from the waist comes there moves nothing")
{
    Tube little(shelf(1, 4));
    const Tube was = little;

    little.slant();
    CHECK(moved(little, was) == 0);
}

TEST_CASE("each line down the cloth goes out for itself")
{
    Tube t([](Corner c, double up) { return c == LEFT && up <= -1 ? 3.0 : 0.0; });
    const Tube was = t;

    t.slant();
    CHECK(t.out(LEFT, 0) > was.out(LEFT, 0) + 2);
    CHECK(t.out(RIGHT, 0) == was.out(RIGHT, 0));
    CHECK(t.out(BACK, 0) == was.out(BACK, 0));
}

TEST_CASE(
        "cloth that hangs from a slanted torso follows it: the slant is laid along each cross-section's own directions")
{
    Tube t(shelf(3, 1));
    std::vector<ClothRing> all;

    for (std::array<Vec3, CORNERS> &ring : t.corners) {
        const bool above = all.size() > WAIST;

        all.push_back({ring.data(), ring.size(), {}, {0, 0, 1}, above ? Vec3{0, 0, 1} : Vec3{1, 0, 0}, {0, 1, 0}});
    }
    const Tube was = t;

    slant_to_hips(all, WAIST);
    const Vec3 moved = t.corners[WAIST + 2][BACK] - was.corners[WAIST + 2][BACK];

    CHECK(moved.x == 0);
    CHECK(moved.z < -1);
}

namespace {

/* the back of his cloak from straight behind him: how far it goes out while it falls a pixel, at most, around the waist */
double steepest_cloak(const Pose &pose)
{
    const Part thigh = {
            .name = "Thigh", .bone = Bone::Thigh, .side = Side::Both, .rings = {{0, 5, 5, 5}, {100, 5, 5, 5}}};
    const Part upper = {.name = "Cape",
                        .place = Place::Back,
                        .bone = Bone::Torso,
                        .material = 1,
                        .rings = {{0, 9, 0, 3}, {100, 9, 0, 3}}};
    Part lower = upper;

    lower.name = "Cape below";
    lower.bone = Bone::Hips;
    lower.hang = Hang::Open;
    lower.rings = {{-110, 9, 0, 3}, {0, 9, 0, 3}};
    Figure f = plain_figure({thigh, upper, lower});

    f.worn = {{Place::Back, "Cloak", {}, {}}};
    const Surface s = figure_surface(f, pose);
    const double waist = place_bones(f.body, pose).bone(Bone::Hips, Side::Right).from.z;
    /* how far behind him the cloak is at a height, in the middle of a buttock */
    const auto behind = [&](double z) {
        double back = 0;

        for (const Surface::Triangle &t : s.triangles) {
            for (int e = 0; t.material == 1 && e < 3; e++) {
                const Vec3 &a = s.corners[(size_t)t.corners[(size_t)e]].at,
                           &b = s.corners[(size_t)t.corners[(size_t)(e + 1) % 3]].at;

                if (std::min(a.z, b.z) <= z && std::max(a.z, b.z) >= z && a.z != b.z) {
                    const Vec3 on = a + (b - a) * ((z - a.z) / (b.z - a.z));

                    back = on.y > 1 && on.y < 7 ? std::max(back, -on.x) : back;
                }
            }
        }
        return back;
    };
    double most = 0;

    for (double z = waist + 6; z > waist - 3; z -= 0.5) {
        most = std::max(most, behind(z - 1) - behind(z));
    }
    return most;
}

} // namespace

TEST_CASE("a leg that steps back makes no shelf in his cloak at the waist")
{
    Pose step;

    for (double Pose::*leg : {&Pose::right_leg, &Pose::left_leg}) {
        step.*leg = -35;
    }
    CHECK(steepest_cloak({}) < 1);
    CHECK(steepest_cloak(step) < 1);
}
