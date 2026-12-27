/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What he holds goes around him: it is turned in the hand, as little as it takes. */
#include "figures_test.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "figure/clear_arms.h"
#include "figure/skeleton.h"
#include "figure/surface.h"

namespace {

constexpr double RADIUS = 5; /* of what is in its way */
const double HIGH = place_bones(Body{}, Pose{}).bone(Bone::Hips, Side::Right).from.z;

Part tube(Bone bone, Side side, double from, double to, double radius, Place worn_at = Place::Body)
{
    Part p;

    p.name = "Tube";
    p.bone = bone;
    p.side = side;
    p.worn_at = worn_at;
    p.rings = {{from, radius, radius, radius}, {to, radius, radius, radius}};
    return p;
}

/* a man of nothing but these, with a stick */
Figure with(std::vector<Part> parts, double stick = 0.5, Side hand = Side::Right)
{
    parts.push_back(tube(Bone::Weapon, hand, 0, 100, stick));
    return plain_figure(std::move(parts));
}

const Part TRUNK = tube(Bone::Hips, Side::Middle, -100, 200, RADIUS);

PlacedBone &weapon_of(Skeleton &s, Side side = Side::Right)
{
    return s.bones[(int)Bone::Weapon][side == Side::Left ? 1 : 0];
}

/* he stands, and what he holds goes from here towards there, wherever his arm is */
Skeleton holding(const Figure &f, const Vec3 &from, const Vec3 &towards, Side side = Side::Right)
{
    Skeleton s = place_bones(f.body, {});
    PlacedBone &w = weapon_of(s, side);

    w.from = from;
    w.along = unit(towards - from);
    w.front = unit(cross(w.along, std::abs(w.along.z) < 0.7 ? Vec3{0, 0, 1} : Vec3{1, 0, 0}));
    w.out = cross(w.along, w.front);
    return s;
}

/* how near the stick, from this percent of it on, comes to the middle of a bone */
double nearest(const PlacedBone &stick, const PlacedBone &bone, double from = 0)
{
    double least = 1000;

    for (double at = from; at <= 100; at++) {
        const Vec3 d = stick.point(at) - bone.from;

        least = std::min(least, length(d - bone.along * dot(d, bone.along)));
    }
    return least;
}

double turned_by(const PlacedBone &a, const PlacedBone &b)
{
    return std::acos(std::clamp(dot(a.along, b.along), -1.0, 1.0)) * 180 / std::numbers::pi;
}

/* the same with everything else of him in its place */
Skeleton cleared(const Figure &f, const Skeleton &was)
{
    Skeleton is = was;

    clear_weapons(is, f);
    for (int b = 0; b < BONES; b++) {
        for (int i = 0; i < 2; i++) {
            if ((Bone)b != Bone::Weapon) {
                CHECK(length(is.bones[b][i].from - was.bones[b][i].from) == 0);
                CHECK(length(is.bones[b][i].along - was.bones[b][i].along) == 0);
            } else {
                CHECK_MESSAGE(length(is.bones[b][i].from - was.bones[b][i].from) == 0, "it stays in the hand");
            }
        }
    }
    return is;
}

const Vec3 BESIDE{0, -12, HIGH};

} // namespace

TEST_CASE("a weapon that goes through him is turned until it lies on him, and no farther")
{
    const Figure he = with({TRUNK});

    for (const double past : {1.0, 3.0, -2.0}) { /* pixels before his middle that it is aimed at */
        const Skeleton was = holding(he, BESIDE, {past, 0, HIGH}), is = cleared(he, was);
        const PlacedBone &trunk = was.bone(Bone::Hips, Side::Right);

        CAPTURE(past);
        CHECK(nearest(was.bone(Bone::Weapon, Side::Right), trunk) < 3.1);
        CHECK(nearest(is.bone(Bone::Weapon, Side::Right), trunk) > RADIUS - 0.1);
        CHECK(nearest(is.bone(Bone::Weapon, Side::Right), trunk) < RADIUS + 1);
        CHECK_MESSAGE(is.bone(Bone::Weapon, Side::Right).along.x * past > 0, "around the side that is nearer");
    }
}

TEST_CASE("a weapon that is outside of him stays as the pose has it")
{
    const Figure he = with({TRUNK});

    for (const Vec3 &towards : {Vec3{7, 0, HIGH}, Vec3{-7, 0, HIGH}, Vec3{0, -30, HIGH}, Vec3{0, -12, HIGH + 10}}) {
        const Skeleton was = holding(he, BESIDE, towards), is = cleared(he, was);

        CHECK(length(is.bone(Bone::Weapon, Side::Right).along - was.bone(Bone::Weapon, Side::Right).along) == 0);
        CHECK(length(is.bone(Bone::Weapon, Side::Right).front - was.bone(Bone::Weapon, Side::Right).front) == 0);
    }
}

TEST_CASE("a blade keeps its shape when it is turned: its flat side turns along")
{
    const Figure he = with({TRUNK});
    const Skeleton is = cleared(he, holding(he, BESIDE, {1, 0, HIGH}));
    const PlacedBone &w = is.bone(Bone::Weapon, Side::Right);

    CHECK(std::abs(dot(w.along, w.front)) < 1e-9);
    CHECK(std::abs(dot(w.along, w.out)) < 1e-9);
    CHECK(std::abs(dot(w.front, w.out)) < 1e-9);
    CHECK(length(w.along) == doctest::Approx(1));
    CHECK(length(w.front) == doctest::Approx(1));
}

TEST_CASE("a thick weapon is turned farther than a thin one")
{
    const auto distance = [](double stick) {
        const Figure he = with({TRUNK}, stick);
        const Skeleton is = cleared(he, holding(he, BESIDE, {1, 0, HIGH}));

        return nearest(is.bone(Bone::Weapon, Side::Right), is.bone(Bone::Hips, Side::Right));
    };

    CHECK(distance(3) > distance(0.5) + 2);
}

TEST_CASE("a weapon goes around his head, his legs and his other arm")
{
    struct Case {
        Bone bone;
        Side side;
        double radius;
    };

    for (const Case &c : {Case{Bone::Head, Side::Middle, 4},
                          {Bone::Thigh, Side::Right, 3},
                          {Bone::Thigh, Side::Left, 3},
                          {Bone::Shin, Side::Right, 2},
                          {Bone::Shin, Side::Left, 2},
                          {Bone::UpperArm, Side::Left, 2},
                          {Bone::Forearm, Side::Left, 2},
                          {Bone::Hand, Side::Left, 2},
                          {Bone::UpperArm, Side::Right, 2}}) {
        const Figure he = with({tube(c.bone, c.side, 0, 100, c.radius)});
        const PlacedBone bone = place_bones(he.body, {}).bone(c.bone, c.side);
        const Vec3 at = bone.point(50);
        const Skeleton was = holding(he, {at.x + 11, at.y, at.z}, {at.x, at.y + 0.5, at.z}), is = cleared(he, was);

        CAPTURE((int)c.bone);
        CAPTURE((int)c.side);
        CHECK(nearest(was.bone(Bone::Weapon, Side::Right), bone) < 0.6);
        const PlacedBone &w = is.bone(Bone::Weapon, Side::Right);
        double inside = 0;

        for (double part = 0; part <= 100; part++) { /* it may go over the end of a hand or under it */
            const Vec3 d = w.point(part) - bone.from;
            const double along = dot(d, bone.along);

            if (along > 0 && along < bone.length) {
                inside = std::max(inside, c.radius - length(d - bone.along * along));
            }
        }
        CHECK(inside < 0.7);
    }
}

TEST_CASE("the arm that holds it is not in its way, nor is the other hand at the hilt")
{
    for (const Bone bone : {Bone::Forearm, Bone::Hand}) {
        const Figure he = with({tube(bone, Side::Both, 0, 100, 2)});
        const PlacedBone own = place_bones(he.body, {}).bone(bone, Side::Right);
        const PlacedBone other = place_bones(he.body, {}).bone(bone, Side::Left);
        const Vec3 at = own.point(50), there = other.point(50);
        const Skeleton through = holding(he, {at.x + 11, at.y, at.z}, at);
        const Skeleton near = holding(he, {there.x - 3, there.y, there.z}, {there.x + 20, there.y, there.z});

        CAPTURE((int)bone);
        CHECK(turned_by(cleared(he, through).bone(Bone::Weapon, Side::Right),
                        through.bone(Bone::Weapon, Side::Right)) == 0);
        CHECK(turned_by(cleared(he, near).bone(Bone::Weapon, Side::Right), near.bone(Bone::Weapon, Side::Right)) == 0);
    }
}

TEST_CASE("near the hand only his other arm may be where the weapon is")
{
    const Figure he = with({tube(Bone::Hips, Side::Middle, -100, 200, 1.5)});
    const Skeleton was = holding(he, {0, -4, HIGH}, {0.2, 0, HIGH}), is = cleared(he, was);

    CHECK(nearest(is.bone(Bone::Weapon, Side::Right), is.bone(Bone::Hips, Side::Right)) > 1.2);
}

TEST_CASE("a cloak, hair and a beard give way to a weapon, a robe does not")
{
    const auto turns = [](Part p) {
        const Figure he = with({std::move(p)});
        const Skeleton was = holding(he, BESIDE, {1, 0, HIGH});

        return turned_by(cleared(he, was).bone(Bone::Weapon, Side::Right), was.bone(Bone::Weapon, Side::Right)) > 0;
    };
    Part robe = TRUNK, flap = TRUNK, cloak = TRUNK;

    robe.hang = Hang::Closed;
    flap.hang = Hang::Flap;
    cloak.hang = Hang::Open;
    cloak.worn_at = Place::Back;
    CHECK(turns(robe));
    CHECK_FALSE(turns(flap));
    CHECK_FALSE(turns(cloak));
}

TEST_CASE("over a shin a robe is in the way too, if it is that long")
{
    const auto distance = [](double down) {
        Part robe = tube(Bone::Hips, Side::Middle, down, 0, 0.1);

        robe.hang = Hang::Closed;
        const Figure he = with({tube(Bone::Shin, Side::Right, 0, 100, 2), robe});
        const PlacedBone shin = place_bones(he.body, {}).bone(Bone::Shin, Side::Right);
        const Vec3 at = shin.point(50);
        const Skeleton is = cleared(he, holding(he, {at.x + 11, at.y, at.z}, {at.x, at.y - 0.5, at.z}));

        return nearest(is.bone(Bone::Weapon, Side::Right), shin);
    };

    CHECK(distance(-170) > distance(-60) + 0.3);
}

TEST_CASE("a long weapon is looked at from one end to the other")
{
    /* something thin, wherever along the stick it is */
    for (double away = 8; away <= 38; away += 0.5) {
        Figure he = with({tube(Bone::Hips, Side::Middle, -100, 200, 1.2)});

        he.body.weapon = 40;
        const Skeleton was = holding(he, {0, -away, HIGH}, {0.2, 0, HIGH}), is = cleared(he, was);

        CAPTURE(away);
        CHECK(nearest(is.bone(Bone::Weapon, Side::Right), is.bone(Bone::Hips, Side::Right)) > 0.7);
    }
}

TEST_CASE("a weapon does not go into the ground, and one that is above it is let be")
{
    const Figure he = with({});
    const Skeleton down = cleared(he, holding(he, {5, -5, 8}, {15, -5, 0}));
    const Skeleton over = holding(he, {5, -5, 14}, {15, -5, 12});

    CHECK(down.bone(Bone::Weapon, Side::Right).point(100).z > 0);
    CHECK(down.bone(Bone::Weapon, Side::Right).point(100).z < 1.5);
    const Figure thick = with({}, 2);

    CHECK_MESSAGE(cleared(thick, holding(thick, {5, -5, 8}, {15, -5, 0})).bone(Bone::Weapon, Side::Right).point(100).z >
                          1.5,
                  "nor does the half of it that is below its middle");
    CHECK(turned_by(cleared(he, over).bone(Bone::Weapon, Side::Right), over.bone(Bone::Weapon, Side::Right)) == 0);
}

TEST_CASE("what is in his left hand goes around him as well, and each hand's thing for itself")
{
    const Figure he = with({TRUNK}, 0.5, Side::Left);
    const Skeleton was = holding(he, {0, 12, HIGH}, {1, 0, HIGH}, Side::Left), is = cleared(he, was);
    const Skeleton empty = holding(he, BESIDE, {1, 0, HIGH});

    CHECK(nearest(is.bone(Bone::Weapon, Side::Left), is.bone(Bone::Hips, Side::Left)) > RADIUS - 0.1);
    CHECK_MESSAGE(
            turned_by(cleared(he, empty).bone(Bone::Weapon, Side::Right), empty.bone(Bone::Weapon, Side::Right)) == 0,
            "there is nothing in his right hand");
}

TEST_CASE("a weapon is turned by 60 degrees at most")
{
    const Figure he = with({tube(Bone::Hips, Side::Middle, -100, 200, 11.4)});
    const Skeleton was = holding(he, BESIDE, {0.1, 0, HIGH}), is = cleared(he, was);

    CHECK(turned_by(is.bone(Bone::Weapon, Side::Right), was.bone(Bone::Weapon, Side::Right)) <= 60.01);
    CHECK_MESSAGE(turned_by(is.bone(Bone::Weapon, Side::Right), was.bone(Bone::Weapon, Side::Right)) > 45,
                  "as far as it helps, though it stays in him");
}

TEST_CASE("the pictures show the weapon where it was turned to")
{
    const auto middle_of_stick = [](std::vector<Part> parts) {
        Pose across;

        across.right_arm = 22; /* before his chest, and the stick points back at it */
        across.right_arm_out = -13;
        across.right_arm_turn = -43;
        across.right_elbow = 61;
        across.weapon = 159;
        across.weapon_out = 20;
        const Figure he = with(std::move(parts));
        const Surface s = figure_surface(he, across);
        Vec3 all;
        int corners = 0;

        for (const Surface::Triangle &t : s.triangles) {
            if (s.pieces[(size_t)t.piece].bone == Bone::Weapon) {
                for (const int c : t.corners) {
                    all += s.corners[(size_t)c].at;
                    corners++;
                }
            }
        }
        REQUIRE(corners > 0);
        return all * (1.0 / corners);
    };

    CHECK(length(middle_of_stick({tube(Bone::Hips, Side::Middle, -100, 200, 4)}) - middle_of_stick({})) > 1);
}
