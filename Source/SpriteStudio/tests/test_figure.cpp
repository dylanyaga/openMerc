/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The body in a pose, the outlines of its parts, and the files. */
#include "figures_test.h"

#include <algorithm>

#include "figure/figure_text.h"
#include "figure/skeleton.h"
#include "figure/outline.h"
#include "figure/surface.h"
#include "figure/worn.h"

namespace {

Vec3 end_of(const PlacedBone &b)
{
    return b.point(100);
}

bool near(const Vec3 &a, const Vec3 &b)
{
    return length(a - b) < 1e-9;
}

/* the part's corners, how far they reach along one of the axes */
double reach(const Surface &s, const Vec3 &axis)
{
    double most = -1000;

    for (const Surface::Corner &c : s.corners) {
        most = std::max(most, dot(c.at, axis));
    }
    return most;
}

} // namespace

TEST_CASE("a body without any angle stands upright on both feet")
{
    const Body b;
    const Skeleton s = place_bones(b, {});
    const double hips = b.thigh + b.shin + b.ankle;

    CHECK(near(s.bone(Bone::Hips, Side::Middle).from, {0, 0, hips}));
    CHECK(near(end_of(s.bone(Bone::Torso, Side::Middle)), {0, 0, hips + b.torso}));
    CHECK(near(end_of(s.bone(Bone::Head, Side::Middle)), {0, 0, hips + b.torso + b.neck + b.head}));
    CHECK(near(s.bone(Bone::Foot, Side::Left).from, {0, b.hip, b.ankle}));
    CHECK(near(end_of(s.bone(Bone::Foot, Side::Right)), {b.foot, -b.hip, b.ankle}));
    const double wrist = hips + b.torso - b.shoulder_drop - b.upper_arm - b.forearm;

    CHECK(near(end_of(s.bone(Bone::Forearm, Side::Right)), {0, -b.shoulder, wrist}));
}

TEST_CASE("each angle moves its limb the way its name says")
{
    const Body b;
    Pose p;

    SUBCASE("arm forwards, elbow up")
    {
        p.right_arm = 90;
        p.right_elbow = 90;
        const Skeleton s = place_bones(b, p);

        CHECK(near(s.bone(Bone::UpperArm, Side::Right).along, {1, 0, 0}));
        CHECK(near(s.bone(Bone::Forearm, Side::Right).along, {0, 0, 1}));
        CHECK(near(s.bone(Bone::UpperArm, Side::Left).along, {0, 0, -1}));
    }
    SUBCASE("both arms outwards")
    {
        p.right_arm_out = p.left_arm_out = 90;
        const Skeleton s = place_bones(b, p);

        CHECK(near(s.bone(Bone::UpperArm, Side::Right).along, {0, -1, 0}));
        CHECK(near(s.bone(Bone::UpperArm, Side::Left).along, {0, 1, 0}));
    }
    SUBCASE("the arm turned outwards takes the bent elbow with it")
    {
        p.right_arm_turn = p.left_arm_turn = p.right_elbow = p.left_elbow = 90;
        const Skeleton s = place_bones(b, p);

        CHECK(near(s.bone(Bone::Forearm, Side::Right).along, {0, -1, 0}));
        CHECK(near(s.bone(Bone::Forearm, Side::Left).along, {0, 1, 0}));
    }
    SUBCASE("the weapon, forwards and outwards")
    {
        p.weapon = 90;
        CHECK(near(place_bones(b, p).bone(Bone::Weapon, Side::Right).along, {1, 0, 0}));
        p.weapon = 0;
        p.weapon_out = 90;
        CHECK(near(place_bones(b, p).bone(Bone::Weapon, Side::Right).along, {0, -1, 0}));
    }
    SUBCASE("leg forwards, the shin back down, the toes up")
    {
        p.left_leg = p.left_knee = 90;
        p.left_ankle = 45;
        const Skeleton s = place_bones(b, p);

        CHECK(near(s.bone(Bone::Thigh, Side::Left).along, {1, 0, 0}));
        CHECK(near(s.bone(Bone::Shin, Side::Left).along, {0, 0, -1}));
        CHECK(near(s.bone(Bone::Foot, Side::Left).along, unit({1, 0, 1})));
    }
    SUBCASE("the torso takes arms and head along, not the legs")
    {
        p.lean = 90;
        const Skeleton s = place_bones(b, p);

        CHECK(near(s.bone(Bone::Head, Side::Middle).along, {1, 0, 0}));
        CHECK(near(s.bone(Bone::UpperArm, Side::Left).along, {-1, 0, 0}));
        CHECK(near(s.bone(Bone::Hips, Side::Middle).along, {0, 0, 1}));
        CHECK(near(s.bone(Bone::Thigh, Side::Left).along, {0, 0, -1}));
    }
    SUBCASE("sway to the right, twist and look to the left, nod forwards")
    {
        p.sway = 90;
        CHECK(near(place_bones(b, p).bone(Bone::Torso, Side::Middle).along, {0, -1, 0}));
        p.sway = 0;
        p.twist = 90;
        CHECK(near(place_bones(b, p).bone(Bone::Torso, Side::Middle).front, {0, 1, 0}));
        p.twist = 0;
        p.look = 90;
        CHECK(near(place_bones(b, p).bone(Bone::Head, Side::Middle).front, {0, 1, 0}));
        p.look = 0;
        p.nod = 90;
        CHECK(near(place_bones(b, p).bone(Bone::Head, Side::Middle).along, {1, 0, 0}));
    }
}

TEST_CASE("the lower foot is on the ground in any pose, and `rise` lifts it")
{
    const Body b;
    Pose p;
    const auto lowest = [&] {
        const Skeleton s = place_bones(b, p);
        double low = 1000;

        for (const Side side : {Side::Right, Side::Left}) {
            const PlacedBone &f = s.bone(Bone::Foot, side);

            low = std::min({low, (f.from - f.along * b.heel - f.front * b.ankle).z,
                            (f.from + f.along * b.foot - f.front * b.ankle).z});
        }
        return low;
    };

    for (const double knee : {0.0, 40.0, 110.0}) {
        for (const double leg : {-30.0, 0.0, 55.0}) {
            p.right_knee = knee;
            p.right_leg = leg;
            p.left_leg = -leg / 2;
            p.rise = 0;
            CHECK(lowest() == doctest::Approx(0));
            p.rise = 3;
            CHECK(lowest() == doctest::Approx(3));
        }
    }
    CHECK(place_bones(b, {.forward = 4}).bone(Bone::Hips, Side::Middle).from.x == doctest::Approx(4));
}

TEST_CASE("an outline goes through its rings and never beyond the two it is between")
{
    const std::vector<Ring> rings = {{0, 2, 5, 1}, {10, 6, 1, 1}, {60, 6, 1, 4}, {100, 1, 3, 0}};

    for (const Ring &r : rings) {
        const Ring here = outline_at(rings, r.at);

        CHECK(here.wide == doctest::Approx(r.wide));
        CHECK(here.fore == doctest::Approx(r.fore));
        CHECK(here.back == doctest::Approx(r.back));
    }
    for (size_t i = 0; i + 1 < rings.size(); i++) {
        for (double at = rings[i].at; at < rings[i + 1].at; at += 0.5) {
            const Ring here = outline_at(rings, at);

            for (double Ring::*w : {&Ring::wide, &Ring::fore, &Ring::back}) {
                const auto [least, most] = std::minmax(rings[i].*w, rings[i + 1].*w);
                const bool between = here.*w >= least - 1e-9 && here.*w <= most + 1e-9;

                CHECK(between);
            }
        }
    }
    CHECK(outline_at(rings, -50) == rings.front());
    CHECK(outline_at(rings, 500).wide == doctest::Approx(1));
}

TEST_CASE("a part is as large as its rings and round ends say, on both sides of him")
{
    Part p;

    p.bone = Bone::Thigh;
    p.side = Side::Both;
    p.rings = {{0, 3, 4, 1}, {100, 3, 4, 1}};
    p.round_end = 2;
    p.shift_out = 1;
    p.shift_front = 0.5;
    const Body b;
    const Skeleton bones = place_bones(b, {});

    for (const Side side : {Side::Right, Side::Left}) {
        const PlacedBone &bone = bones.bone(Bone::Thigh, side);
        const double left = side == Side::Left ? 1 : -1;
        Surface s;

        add_part(s, p, bone);
        CHECK(reach(s, {1, 0, 0}) == doctest::Approx(4.5));
        CHECK(reach(s, {-1, 0, 0}) == doctest::Approx(0.5));
        CHECK(reach(s, {0, left, 0}) == doctest::Approx(b.hip + 4));
        CHECK(reach(s, {0, 0, 1}) == doctest::Approx(bone.from.z));
        CHECK(reach(s, {0, 0, -1}) == doctest::Approx(-(bone.from.z - b.thigh - 2)));

        const Vec3 middle = bone.point(50) + Vec3{0.5, left, 0};
        int inwards = 0;

        for (const Surface::Corner &c : s.corners) {
            inwards += dot(c.normal, c.at - middle) <= 0;
        }
        CHECK(inwards == 0);
    }
    /* a mirror image for a bone he has one of; once if it is in the middle */
    Figure f = plain_figure({ball(Bone::Head, Side::Both, 50, 1)});

    f.parts[0].shift_out = 3;
    CHECK(reach(figure_surface(f, {}), {0, 1, 0}) == doctest::Approx(4));
    CHECK(reach(figure_surface(f, {}), {0, -1, 0}) == doctest::Approx(4));
    const size_t twice = figure_surface(f, {}).triangles.size();

    f.parts[0].side = Side::Middle;
    CHECK(figure_surface(f, {}).triangles.size() * 2 == twice);
}

TEST_CASE("a coarse mesh has fewer triangles, the same length and nearly the same width")
{
    Part p;

    p.bone = Bone::Hips;
    p.rings = {{0, 3, 2, 2}, {100, 3, 2, 2}};
    p.round_end = 1;
    const PlacedBone bone = place_bones({}, {}).bone(Bone::Hips, Side::Middle);
    Surface fine, coarse;

    add_part(fine, p, bone);
    add_part(coarse, p, bone, {.around = 8, .between = 1, .round_end = 2});
    CHECK(coarse.triangles.size() * 3 < fine.triangles.size());
    for (const Vec3 &axis : {Vec3{0, 0, 1}, Vec3{0, 0, -1}, Vec3{1, 0, 0}, Vec3{0, 1, 0}}) {
        CHECK(reach(coarse, axis) == doctest::Approx(reach(fine, axis)));
    }
    const Vec3 between = unit({1, 0.4, 0});

    CHECK(reach(coarse, between) > 0.9 * reach(fine, between));
    CHECK(coarse.corners.size() == 8 * (2 + 1 + 3)); /* the slices: a round end, the first ring, the other end */
}

TEST_CASE("a square part is as wide as a round one and has corners")
{
    Part p;

    p.bone = Bone::Hips;
    p.rings = {{0, 3, 2, 2}, {100, 3, 2, 2}};
    const PlacedBone bone = place_bones({}, {}).bone(Bone::Hips, Side::Middle);
    const Vec3 to_corner = unit({2, 3, 0});
    Surface round, square;

    add_part(round, p, bone);
    p.square = 100;
    add_part(square, p, bone);
    for (const Vec3 &axis : {Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, -1, 0}}) {
        CHECK(reach(square, axis) == doctest::Approx(reach(round, axis)));
    }
    CHECK(reach(round, to_corner) < 2.8);
    CHECK(reach(square, to_corner) > 3.2); /* the corner of a box: 3.6 */
}

TEST_CASE("a figure is the same after it was written and read")
{
    Figure f = plain_figure({ball(Bone::Shin, Side::Both, 20, 1.5), ball(Bone::Head, Side::Middle, 40, 2, 1)});

    f.parts[0].rings = {{-10, 1.2, 2.3, 0.4}, {110, 1, -0.5, 1.5}};
    f.parts[0].shift_front = -0.7;
    f.parts[1].rings = {{0, 1, 1, 1}, {50, 2, 2, 2}, {100, 0, 0, 0}};
    f.parts[0].square = 45;
    f.body.thigh = 17.3;
    f.name = "A \"quoted\" name";
    Figure back;
    std::string err;

    REQUIRE_MESSAGE(figure_from_toml(figure_toml(f), back, err), err);
    CHECK(back == f);
}

TEST_CASE("a pose set is the same after it was written and read")
{
    PoseSet s = PoseSet::still(odd_pose()), back;
    std::string err;

    s.name = "Test";
    s.walk[3].lean = -4.5;
    s.actions[7][7].weapon = 91.2;
    s.turn = {1, 10.5, 20, 44.9};
    REQUIRE_MESSAGE(poses_from_toml(poses_toml(s), back, err), err);
    CHECK(back == s);
}

TEST_CASE("what a pose file leaves out is standing still")
{
    PoseSet s;
    std::string err;

    REQUIRE_MESSAGE(
            poses_from_toml("values = [\"lean\"]\nstand = [35]\nbow = [[0],[1],[2],[3],[4],[5],[6],[7]]\n", s, err),
            err);
    CHECK(s.stand.lean == 3.5);
    CHECK(s.walk[5] == s.stand);
    CHECK(s.actions[0][2] == s.stand);
    CHECK(s.actions[4][7].lean == 0.7); /* the bow */
    CHECK(s.actions[4][7].left_arm == 0);
}

TEST_CASE("a material's grain is kept in the file, and is left out where there is none")
{
    const std::string start = "name = \"A\"\nposes = \"b\"\n";
    Figure f, back;
    std::string err;

    REQUIRE_MESSAGE(figure_from_toml(start + "materials = [[\"steel\", 1, 2, 3, 4, 5, 6, 7, 16], "
                                             "[\"skin\", 1, 2, 3, 4, 5, 6, 7]]\n",
                                     f, err),
                    err);
    CHECK(f.materials[0].grain == 16);
    CHECK(f.materials[1].grain == 0);
    const std::string text = figure_toml(f);

    CHECK(text.find("[\"steel\", 1, 2, 3, 4, 5, 6, 7, 16]") != std::string::npos);
    CHECK(text.find("[\"skin\", 1, 2, 3, 4, 5, 6, 7]") != std::string::npos);
    REQUIRE_MESSAGE(figure_from_toml(text, back, err), err);
    CHECK(back == f);
}

TEST_CASE("a material's pattern is kept in the file")
{
    const std::string start = "name = \"A\"\nposes = \"b\"\n";
    Figure f, back;
    std::string err;

    REQUIRE_MESSAGE(
            figure_from_toml(start + "materials = [[\"skin\", 1, 2, 3, 4, 5, 6, 7, 0, \"spots\", 40]]\n", f, err), err);
    CHECK(f.materials[0].pattern == Pattern::Spots);
    CHECK(f.materials[0].marked == 40);
    REQUIRE_MESSAGE(figure_from_toml(figure_toml(f), back, err), err);
    CHECK(back == f);
    CHECK_FALSE(figure_from_toml(start + "materials = [[\"skin\", 1, 2, 3, 4, 5, 6, 7, 0, \"spots\"]]\n", back, err));
    CHECK(err == "skin: a pattern needs a strength");
}

TEST_CASE("a file with a mistake is refused and the mistake is named")
{
    const std::string start = "name = \"A\"\nposes = \"b\"\nmaterials = [[\"skin\", 1, 2, 3, 4, 5, 6, 7]]\n";
    const auto part = [&start](const std::string &bone, const std::string &side, const std::string &material,
                               const std::string &rings) {
        return start + "parts = [[\"Arm\", \"" + bone + "\", \"" + side + "\", \"" + material +
               "\", 0, [0, 0], [0, 0], " + rings + "]]\n";
    };
    const std::string rings = "[0, 10, 10, 10], [100, 10, 10, 10]";
    const auto told = [](const std::string &text) {
        Figure f = plain_figure({});
        const Figure before = f;
        std::string err;

        CHECK_FALSE(figure_from_toml(text, f, err));
        CHECK(f == before);
        return err;
    };
    Figure f;
    std::string err;

    REQUIRE_MESSAGE(figure_from_toml(part("hand", "both", "skin", rings), f, err), err);
    CHECK(told(start + "tail = 5\n") == "unknown setting: tail");
    CHECK(told(start + "thigh = 601\n") == "thigh must be a number from 0 to 600");
    CHECK(told("name = \"A\"\n") == "the name of the poses is missing");
    CHECK(told(part("wing", "both", "skin", rings)) == "Arm: the bone is unknown: wing");
    CHECK(told(part("hand", "up", "skin", rings)) == "Arm: the side is unknown: up");
    CHECK(told(part("hand", "both", "gold", rings)) == "Arm: there is no material gold");
    CHECK(told(part("hand", "middle", "skin", rings)) ==
          "Arm: there are two of this bone, so its side cannot be the middle");
    CHECK(told(part("hand", "both", "skin", "[0, 1, 1, 1]")).find("must be a list") != std::string::npos);
    CHECK(told(part("hand", "both", "skin", "[50, 1, 1, 1], [50, 1, 1, 1]")) ==
          "Arm: ring 2 must lie beyond the one before it");
    CHECK(told(part("hand", "both", "skin", "[0, 1, 1, -5], [50, 1, 1, 1]")) ==
          "Arm: ring 1: its front is behind its back");
    CHECK(told("name = \n") != "");

    PoseSet s;

    CHECK_FALSE(poses_from_toml("name = \"A\"\n", s, err));
    CHECK(err == "the pose for standing is missing");
    CHECK_FALSE(poses_from_toml("values = [\"tail\"]\nstand = [1]\n", s, err));
    CHECK(err == "values: unknown value: tail");
    CHECK_FALSE(poses_from_toml("values = [\"lean\"]\nstand = [1201]\n", s, err));
    CHECK(err == "stand, lean must be a number from -900 to 1200");
    CHECK_FALSE(poses_from_toml("values = [\"lean\"]\nstand = [1]\nwalk = [[1]]\n", s, err));
    CHECK(err == "walk must be a list of 8 items");
}

TEST_CASE("a figure is read with the pose set beside it")
{
    const Scratch s;
    Figure f = plain_figure({ball(Bone::Head, Side::Middle, 50, 3)}), figure;
    PoseSet p = PoseSet::still(odd_pose()), poses;
    std::string err;

    p.name = "Test";
    REQUIRE(save_text(figure_toml(f), s.file("a.toml"), err));
    CHECK_FALSE(load_figure(s.file("a.toml"), figure, poses, err));
    CHECK(err == "Cannot read " + (s.dir / "poses" / "test.toml").string());
    std::filesystem::create_directories(s.dir / "poses");
    REQUIRE(save_text(poses_toml(p), s.file("poses/test.toml"), err));
    REQUIRE_MESSAGE(load_figure(s.file("a.toml"), figure, poses, err), err);
    CHECK(figure == f);
    CHECK(poses == p);
    CHECK_FALSE(save_text("x", s.file("nowhere/a.toml"), err));
    CHECK(err == "Cannot write " + s.file("nowhere/a.toml"));
}

TEST_CASE("each triangle knows which part of him it is of, and on which side")
{
    Part arm = ball(Bone::Forearm, Side::Both, 50, 1), hat = ball(Bone::Head, Side::Middle, 90, 2);

    arm.name = "Arm";
    hat.name = "Hat";
    hat.place = Place::Hat;
    Figure f = plain_figure({arm, hat});

    f.worn = {{Place::Hat, "Hat", {}, {}}};
    const Surface s = figure_surface(f, {});
    std::vector<int> of(s.pieces.size());

    REQUIRE(s.pieces.size() == 3);
    for (const Surface::Triangle &t : s.triangles) {
        const Surface::Piece &p = s.pieces.at((size_t)t.piece);
        const Vec3 at = s.corners[(size_t)t.corners[0]].at;

        of[(size_t)t.piece]++;
        CHECK(p.side == (p.name == "Hat" ? Side::Middle
                         : at.y < 0      ? Side::Right
                                         : Side::Left)); /* his right: under 0 */
    }
    CHECK(std::ranges::find(of, 0) == of.end());
    CHECK(s.pieces[2].name == "Hat");
    CHECK(s.pieces[2].worn_at == Place::Hat);
    CHECK(s.pieces[2].bone == Bone::Head);
}

TEST_CASE("a spider is measured by names no person is, is written and read back, and has bones of its own")
{
    for (const SpiderMeasure &s : SPIDER_MEASURES) {
        const std::string name = s.name;

        CHECK(std::ranges::none_of(BODY_MEASURES, [&name](const BodyMeasure &m) { return name == m.name; }));
    }
    Figure spider = plain_figure({ball(Bone::Hips, Side::Middle, 0, 3)});

    spider.kind = BodyKind::Spider;
    spider.poses = "spider";
    spider.spider.leg_root = 2.3;
    spider.spider.angle4 = 150;

    Figure read;
    std::string err;
    const std::string text = figure_toml(spider);

    REQUIRE_MESSAGE(figure_from_toml(text, read, err), err);
    CHECK(read.kind == BodyKind::Spider);
    CHECK(read.spider == spider.spider);
    CHECK(figure_toml(read) == text);

    spider.parts.front().bone = Bone::Torso; /* a person's */
    CHECK_FALSE(figure_from_toml(figure_toml(spider), read, err));
    CHECK(err.find("a spider has no torso") != std::string::npos);
}

TEST_CASE("a spider stands on eight legs, its tips level and as far to the one side as to the other")
{
    const Skeleton s = place_spider(SpiderBody{}, Pose{});

    for (int leg = 0; leg < 4; leg++) {
        const Bone last = (Bone)((int)Bone::Lower1 + 3 * leg);
        const Vec3 right = s.bone(last, Side::Right).point(100), left = s.bone(last, Side::Left).point(100);

        CHECK(right.z == doctest::Approx(SpiderBody{}.ground));
        CHECK(left.z == doctest::Approx(right.z));
        CHECK(left.x == doctest::Approx(right.x));
        CHECK(left.y == doctest::Approx(-right.y));
        CHECK(left.y > 5);
    }
}

TEST_CASE("a spider's legs are of one piece each, from its body over a knee to the ground")
{
    const SpiderBody b;
    Pose lifted;

    lifted.right_lift1 = lifted.left_lift1 = lifted.right_lift2 = lifted.left_lift2 = 4;
    lifted.right_lift3 = lifted.left_lift3 = lifted.right_lift4 = lifted.left_lift4 = 4;

    const Skeleton s = place_spider(b, {}), up = place_spider(b, lifted);
    double before = b.front; /* where the leg in front of it begins */

    for (int leg = 0; leg < 4; leg++) {
        const auto measure = [&b, leg](const std::string &name) {
            return b.*std::ranges::find(SPIDER_MEASURES, name + std::to_string(leg + 1), &SpiderMeasure::name)->value;
        };
        const auto at = [leg](int part) {
            return (Bone)((int)Bone::Upper1 + 3 * leg + part);
        };

        for (const Side side : {Side::Right, Side::Left}) {
            CAPTURE(leg);
            const PlacedBone &upper = s.bone(at(0), side), &middle = s.bone(at(1), side), &lower = s.bone(at(2), side);
            const Vec3 hip = upper.from, knee = middle.from - hip, tip = end_of(lower) - hip;
            const double left = side == Side::Left ? 1 : -1;

            CHECK(near(end_of(upper), middle.from));
            CHECK(near(end_of(middle), lower.from));
            CHECK(hip.x < before);
            CHECK(hip.x > -1); /* on its trunk, not on what is behind it */
            CHECK(hip.y == doctest::Approx(left * b.leg_root));
            CHECK(hip.z == doctest::Approx(b.ground + b.height + b.hips));
            CHECK(std::hypot(knee.x, knee.y) == doctest::Approx(measure("knee_out")));
            CHECK(knee.z == doctest::Approx(measure("knee_up")));
            CHECK(std::atan2(left * knee.y, knee.x) == doctest::Approx(radians(measure("angle"))));
            CHECK(std::hypot(tip.x, tip.y) == doctest::Approx(measure("foot_out")));
            CHECK(std::atan2(left * tip.y, tip.x) == doctest::Approx(radians(measure("angle"))));
            const double bow = std::hypot(lower.from.x - hip.x, lower.from.y - hip.y) -
                               (measure("knee_out") + measure("foot_out")) / 2;

            CHECK(bow > 0.5); /* its middle joint, a little */
            CHECK(bow < 3);
            /* a lifted leg bends: its knee rises half as much as its tip */
            CHECK(end_of(up.bone(at(2), side)).z == doctest::Approx(end_of(lower).z + 4));
            CHECK(up.bone(at(1), side).from.z == doctest::Approx(middle.from.z + 2));
        }
        before = s.bone(at(0), Side::Left).from.x;
    }
}

TEST_CASE("a spider's head is in front of its trunk, the rear part behind it, and its spit comes out of its head")
{
    const SpiderBody b;
    const Skeleton s = place_spider(b, {});
    const PlacedBone &trunk = s.bone(Bone::Hips, Side::Right), &head = s.bone(Bone::Head, Side::Right),
                     &rear = s.bone(Bone::Abdomen, Side::Right), &spit = s.bone(Bone::Spit, Side::Right);

    CHECK(near(trunk.from, {0, 0, b.ground + b.height}));
    CHECK(near(trunk.along, {1, 0, 0}));
    CHECK(near(head.along, {1, 0, 0}));
    CHECK(near(spit.along, {1, 0, 0}));
    CHECK(head.from.x > b.front);
    CHECK(head.from.z == doctest::Approx(trunk.from.z));
    CHECK(spit.from.x > head.from.x + 1);
    CHECK(near(rear.from, {0, 0, b.ground + b.height + b.hips}));
    CHECK(end_of(rear).x == doctest::Approx(-b.abdomen));
    CHECK(end_of(rear).z > rear.from.z); /* a little up */
    CHECK(end_of(rear).z < rear.from.z + 1);
    CHECK_MESSAGE(rear.front.z > 0.9, "its front is on top: there is the marking");
    for (const PlacedBone *bone : {&trunk, &head, &rear, &spit}) {
        CHECK(bone->from.y == doctest::Approx(0));
    }
}

TEST_CASE("the three directions of a bone are at right angles and one pixel long, of a person and of a spider")
{
    Pose bent; /* every joint, each in its own way */

    for (size_t i = 0; i < std::size(POSE_VALUES); i++) {
        bent.*POSE_VALUES[i].value = 5 + 3.0 * (double)i;
    }
    for (size_t i = 0; i < std::size(SPIDER_POSE_VALUES); i++) {
        bent.*SPIDER_POSE_VALUES[i].value = 2 + 0.3 * (double)i;
    }
    for (const bool spider : {false, true}) {
        const Skeleton s = spider ? place_spider({}, bent) : place_bones({}, bent);
        int there = 0;

        for (int bone = 0; bone < BONES; bone++) {
            for (const Side side : {Side::Right, Side::Left}) {
                const PlacedBone &b = s.bone((Bone)bone, side);

                if (length(b.along) > 0) {
                    CAPTURE(bone);
                    there++;
                    for (const Vec3 &way : {b.along, b.front, b.out}) {
                        CHECK(length(way) == doctest::Approx(1));
                    }
                    CHECK(std::abs(dot(b.along, b.front)) < 1e-9);
                    CHECK(std::abs(dot(b.along, b.out)) < 1e-9);
                    CHECK(std::abs(dot(b.front, b.out)) < 1e-9);
                }
            }
        }
        CHECK(there >= 16);
    }
}

TEST_CASE("nothing made for a person is put on a spider")
{
    Figure spider = plain_figure({ball(Bone::Hips, Side::Middle, 0, 3)});
    Figure look = spider;

    spider.kind = BodyKind::Spider;
    look.worn.push_back({.place = Place::Hat, .name = "a hat"});

    const Figure before = spider;

    put_on(spider, look, Place::Hat);
    CHECK(spider == before);
    take_look(spider, look, {});
    CHECK(spider == before);
}

TEST_CASE("the swing and lift of a spider's legs are kept in a pose file and move that leg alone")
{
    PoseSet set = standing();

    set.walk[2].left_swing3 = 12.5;
    set.walk[2].left_lift3 = 2;

    PoseSet read;
    std::string err;

    REQUIRE_MESSAGE(poses_from_toml(poses_toml(set), read, err), err);
    CHECK(read == set);

    const Skeleton still = place_spider(SpiderBody{}, set.stand), moved = place_spider(SpiderBody{}, set.walk[2]);
    const auto tip = [](const Skeleton &s, int leg, Side side) {
        return s.bone((Bone)((int)Bone::Lower1 + 3 * leg), side).point(100);
    };

    CHECK(tip(moved, 2, Side::Left).z == doctest::Approx(tip(still, 2, Side::Left).z + 2));
    CHECK(tip(moved, 2, Side::Left).x > tip(still, 2, Side::Left).x); /* forwards */
    for (int leg = 0; leg < 4; leg++) {
        for (const Side side : {Side::Right, Side::Left}) {
            if (leg != 2 || side != Side::Left) {
                const Vec3 a = tip(moved, leg, side), b = tip(still, leg, side);

                CHECK(a.x == doctest::Approx(b.x));
                CHECK(a.z == doctest::Approx(b.z));
            }
        }
    }
}

TEST_CASE("each measure of a spider's legs, and each value of a pose, moves the legs it is named after and no others")
{
    const auto same = [](const PlacedBone &a, const PlacedBone &b) {
        const Vec3 from = a.point(0) - b.point(0), to = a.point(100) - b.point(100);

        return std::sqrt(dot(from, from)) + std::sqrt(dot(to, to)) < 1e-9;
    };
    /* the pairs whose bones are elsewhere now, a bit for each: 1 to 8 the right legs, 16 to 128 the left ones */
    const auto moved = [&same](const Skeleton &a, const Skeleton &b) {
        int legs = 0;

        for (int leg = 0; leg < 4; leg++) {
            for (const Side side : {Side::Right, Side::Left}) {
                for (int part = 0; part < 3; part++) {
                    const Bone bone = (Bone)((int)Bone::Upper1 + 3 * leg + part);

                    legs |= same(a.bone(bone, side), b.bone(bone, side)) ? 0
                                                                         : 1 << (side == Side::Left ? leg + 4 : leg);
                }
            }
        }
        return legs;
    };
    const Skeleton still = place_spider(SpiderBody{}, Pose{});
    int asked = 0;

    for (const SpiderMeasure &m : SPIDER_MEASURES) {
        const int leg = std::string(m.name).back() - '1';

        if (leg >= 0 && leg < 4) {
            SpiderBody body;

            INFO(m.name);
            body.*m.value += 1;
            CHECK(moved(place_spider(body, Pose{}), still) == (1 | 16) << leg);
            asked++;
        }
    }
    CHECK(asked == 16);
    for (const PoseValue &v : SPIDER_POSE_VALUES) {
        const std::string name = v.name;
        const int leg = name.back() - '1';

        if (leg >= 0 && leg < 4) {
            Pose pose;

            INFO(name);
            pose.*v.value += 1;
            CHECK(moved(place_spider(SpiderBody{}, pose), still) == (name.starts_with("left") ? 16 : 1) << leg);
            asked++;
        }
    }
    CHECK(asked == 16 + 24);
}

TEST_CASE("a spider reaches out, spins about where it stands, and its spit is seen only when it spits")
{
    Pose stand, reaching, spun, spitting;

    reaching.right_reach1 = 3;
    spun.spin = 90;
    spitting.spit = 6;

    const auto tip = [](const Pose &p) {
        return place_spider(SpiderBody{}, p).bone(Bone::Lower1, Side::Right).point(100);
    };
    const Vec3 a = tip(stand), far = tip(reaching), turned = tip(spun);

    CHECK(std::hypot(far.x, far.y) > std::hypot(a.x, a.y) + 1);
    CHECK(far.z == doctest::Approx(a.z));
    CHECK(turned.x == doctest::Approx(-a.y)); /* to its left */
    CHECK(turned.y == doctest::Approx(a.x));

    Figure spider = plain_figure({ball(Bone::Spit, Side::Middle, 50, 1)});

    spider.kind = BodyKind::Spider;
    CHECK(figure_surface(spider, stand).triangles.empty());
    CHECK_FALSE(figure_surface(spider, spitting).triangles.empty());
}
