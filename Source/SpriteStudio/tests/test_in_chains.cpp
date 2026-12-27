/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the pose alone does not say: irons on who hangs in chains, arms that stay out of the body, and where a shoulder
   piece is on a raised arm. */
#include "figures_test.h"

#include <algorithm>

#include "draw/character_set.h"
#include "edit/pictures.h"
#include "edit/stage.h"
#include "figure/clear_arms.h"
#include "figure/extent.h"
#include "figure/figure_text.h"
#include "figure/irons.h"
#include "figure/skeleton.h"
#include "figure/surface.h"
#include "figure/worn.h"

namespace {

/* a round part as wide everywhere from one end to the other */
Part tube(const char *name, Bone bone, Side side, double from, double to, double wide)
{
    Part p;

    p.name = name;
    p.bone = bone;
    p.side = side;
    p.rings = {{from, wide, wide, wide}, {to, wide, wide, wide}};
    return p;
}

/* a head, hands and shins to put irons on */
Figure prisoner()
{
    return plain_figure({tube("Head", Bone::Head, Side::Middle, 0, 100, 3),
                         tube("Hand", Bone::Hand, Side::Both, 0, 100, 1),
                         tube("Calf", Bone::Shin, Side::Both, 0, 100, 2)});
}

const Part &named(const Figure &f, const std::string &name)
{
    const auto at = std::ranges::find(f.parts, name, &Part::name);

    REQUIRE(at != f.parts.end());
    return *at;
}

Pose hanging()
{
    Pose p;

    p.right_arm_out = p.left_arm_out = 120;
    p.in_irons = true;
    return p;
}

/* a trunk 10 pixels thick from front to back and forearms, which hang free beside it */
Figure stout()
{
    Part trunk = tube("Trunk", Bone::Torso, Side::Middle, -10, 100, 5);

    trunk.rings[0].wide = trunk.rings[1].wide = 4;
    return plain_figure({trunk, tube("Forearm", Bone::Forearm, Side::Both, 0, 100, 1),
                         tube("Hand", Bone::Hand, Side::Both, 0, 100, 1)});
}

/* one arm across his belly, too near to it */
Pose folded(Side side)
{
    Pose p;

    (side == Side::Right ? p.right_arm : p.left_arm) = 20;
    (side == Side::Right ? p.right_arm_turn : p.left_arm_turn) = -80;
    (side == Side::Right ? p.right_elbow : p.left_elbow) = 100;
    return p;
}

Vec3 middle_of(const Surface &s)
{
    Vec3 sum;

    REQUIRE_FALSE(s.corners.empty());
    for (const Surface::Corner &c : s.corners) {
        sum += c.at;
    }
    return sum * (1.0 / (double)s.corners.size());
}

} // namespace

TEST_CASE("how far the parts on a bone reach: all together, and the largest of them")
{
    Figure f = prisoner();
    Part horn = tube("Horn", Bone::Head, Side::Middle, 50, 60, 0.5);
    Part brim = tube("Veil", Bone::Head, Side::Middle, 0, 100, 9);

    horn.shift_front = 6;
    brim.hang = Hang::Open;
    f.parts.push_back(horn);
    f.parts.push_back(brim);
    CHECK_FALSE(extent_at(f, Bone::Neck, Side::Right, 50));
    CHECK_FALSE(extent_at(f, Bone::Head, Side::Right, 101));
    CHECK(extent_at(f, Bone::Head, Side::Right, 55)->front == 6.5);
    CHECK(extent_at(f, Bone::Head, Side::Right, 55)->back == 3);
    CHECK(extent_at(f, Bone::Head, Side::Right, 40)->front == 3); /* the horn is not there */
    CHECK(largest_at(f, Bone::Head, Side::Right, 55)->front == 3);
    f.parts[1].side = Side::Left;
    f.parts[1].shift_out = 0.5;
    CHECK_FALSE(extent_at(f, Bone::Hand, Side::Right, 50));
    CHECK(extent_at(f, Bone::Hand, Side::Left, 50)->out == 1.5);
    CHECK(extent_at(f, Bone::Hand, Side::Left, 50)->in == 0.5);
}

TEST_CASE("irons fit the head, the wrists and the ankles, whatever sticks out of them")
{
    Figure f = prisoner();
    Part horn = tube("Horn", Bone::Head, Side::Both, 50, 100, 0.5);

    horn.shift_out = 5;
    f.parts.push_back(horn);
    put_in_irons(f);
    REQUIRE(f.parts.size() == 9); /* one around the head, two at the hands, two at the feet */
    CHECK(f.materials.back().name == "irons");
    const Part &head = named(f, "Head iron");
    const double over = head.rings[0].wide - 3;

    CHECK(over > 0.5);
    CHECK(over < 1.5);
    CHECK(head.rings[0].fore == 3 + over);
    CHECK(head.side == Side::Middle);
    CHECK(head.material == f.materials.size() - 1);
    CHECK(named(f, "Wrist iron").rings[0].wide == 1 + over);
    CHECK(named(f, "Ankle iron").rings[0].wide == 2 + over);
    CHECK(std::ranges::count(f.parts, Side::Left, &Part::side) == 2);

    Figure hair = prisoner();

    hair.parts.push_back(tube("Hair", Bone::Head, Side::Middle, 0, 100, 4));
    put_in_irons(hair);
    CHECK(named(hair, "Head iron").rings[0].wide == 4 + over); /* over the hair */

    Figure nobody = plain_figure({tube("Trunk", Bone::Torso, Side::Middle, 0, 100, 5)});

    put_in_irons(nobody);
    CHECK(nobody == plain_figure({tube("Trunk", Bone::Torso, Side::Middle, 0, 100, 5)}));
}

TEST_CASE("hair on the skull comes out above the iron, however low it ends")
{
    const auto in_irons = [](Part hair) {
        Figure f = prisoner();

        hair.place = Place::Hair;
        f.parts.push_back(hair);
        f.worn = {{Place::Hair, "Hair", {}, {}}};
        f = as_seen(f);
        put_in_irons(f);
        return f;
    };
    const auto is_seen = [](const Figure &f) {
        const Part &hair = named(f, "Hair");

        return hair.rings.back().at >= named(f, "Head iron").rings.back().at && hair.round_end > 0.5;
    };
    Part low = tube("Hair", Bone::Head, Side::Middle, 0, 70, 3.2);

    low.shift_front = -1;
    const Figure he = in_irons(low);
    const Part &hair = named(he, "Hair"), &iron = named(he, "Head iron");

    CHECK(is_seen(he));
    /* inside the iron, whose lid is seen around it, and in the middle of the head though the hair is behind it */
    CHECK(hair.rings.back().wide < iron.rings.back().wide - 0.5);
    CHECK(hair.rings.back().fore + hair.shift_front == doctest::Approx(hair.rings.back().back - hair.shift_front));
    CHECK(is_seen(in_irons(tube("Hair", Bone::Head, Side::Middle, 0, 40, 3.2))));

    /* a mohawk is above it as it is; a ponytail and braids are not on the skull, nor is long hair on the back */
    Part tail = tube("Hair", Bone::Head, Side::Middle, -50, 60, 1),
         braid = tube("Hair", Bone::Head, Side::Both, -50, 60, 1);

    tail.shift_front = -4;
    braid.shift_out = 3;
    for (const Part &p : {tube("Hair", Bone::Head, Side::Middle, 30, 130, 1), tail, braid,
                          tube("Hair", Bone::Torso, Side::Middle, 50, 60, 3)}) {
        CHECK(named(in_irons(p), "Hair").rings == p.rings);
    }
    CHECK(named(he, "Head").rings == named(prisoner(), "Head").rings); /* only the hair */
}

TEST_CASE("a head without hair on it comes out above the iron itself")
{
    const auto in_irons = [](double head_ends, const std::vector<Part> &more) {
        Figure f = prisoner();

        f.parts[0] = tube("Head", Bone::Head, Side::Middle, 0, head_ends, 3);
        f.parts.insert(f.parts.end(), more.begin(), more.end());
        f.worn = {{Place::Hair, "Hair", {}, {}}};
        f = as_seen(f);
        put_in_irons(f);
        return f;
    };
    const auto is_seen = [](const Figure &f, const char *name) {
        const Part &p = named(f, name);

        return p.rings.back().at >= named(f, "Head iron").rings.back().at && p.round_end > 0.5;
    };
    Part mohawk = tube("Mohawk", Bone::Head, Side::Middle, 30, 130, 1), nose = mohawk,
         hair = tube("Hair", Bone::Head, Side::Middle, 0, 70, 3.2);

    mohawk.place = hair.place = Place::Hair;
    nose = tube("Nose", Bone::Head, Side::Middle, 20, 92, 1);
    nose.shift_front = 3;
    CHECK(is_seen(in_irons(90, {}), "Head"));
    CHECK(is_seen(in_irons(90, {mohawk}), "Head"));
    CHECK_FALSE_MESSAGE(is_seen(in_irons(90, {hair}), "Head"), "his hair is there");
    hair.rings.back().at = 120;
    CHECK_FALSE_MESSAGE(is_seen(in_irons(90, {hair}), "Head"), "so it is when it is high enough by itself");
    CHECK(is_seen(in_irons(90, {nose}), "Head"));
    CHECK_FALSE(is_seen(in_irons(90, {nose}), "Nose"));
    CHECK_FALSE_MESSAGE(is_seen(in_irons(90, {tube("Skull", Bone::Head, Side::Middle, 0, 94, 3)}), "Head"),
                        "only the highest does");
    CHECK_MESSAGE(named(in_irons(110, {}), "Head").rings.back().at == 110, "it is above it as it is");
}

TEST_CASE("who is in chains has neither his hat nor his weapon")
{
    const Figure bare = prisoner();
    Figure armed = bare;

    armed.parts.push_back(tube("Brim", Bone::Head, Side::Middle, 60, 90, 6));
    armed.parts.back().place = Place::Hat;
    armed.parts.push_back(tube("Blade", Bone::Weapon, Side::Right, 0, 100, 1));
    armed.parts.back().place = Place::Weapon;
    armed.worn = {{Place::Hat, "Hat", {}, {"Head"}}, {Place::Weapon, "Sword", {}, {}}};
    CHECK(disarmed(armed) == bare);

    const Picture free = draw_figure(armed, {}, 0), chained = draw_figure(armed, hanging(), 0);
    Pose loose = hanging();

    loose.in_irons = false;
    CHECK(chained == draw_figure(bare, hanging(), 0));
    CHECK_FALSE(chained == draw_figure(bare, loose, 0)); /* the irons are seen */
    CHECK_FALSE(free == draw_figure(bare, {}, 0));       /* he has both as long as he is free */
}

TEST_CASE("how somebody hangs in chains is read for every person, from a file of its own")
{
    Scratch s;
    Figure person = prisoner(), spider = plain_figure({ball(Bone::Hips, Side::Middle, 0, 3)}), read;
    PoseSet poses;
    std::string err;

    spider.kind = BodyKind::Spider;
    std::filesystem::create_directories(s.dir / "poses");
    REQUIRE(save_text(poses_toml(standing()), s.file("poses/test.toml"), err));
    REQUIRE(save_text(figure_toml(person), s.file("person.toml"), err));
    REQUIRE(save_text(figure_toml(spider), s.file("spider.toml"), err));
    REQUIRE_MESSAGE(load_figure(s.file("person.toml"), read, poses, err), err);
    CHECK_FALSE(poses.in_chains); /* there is no such file */

    PoseSet file = PoseSet::still(hanging());

    file.name = "In chains";
    REQUIRE(save_text(poses_toml(file), s.file("poses/in_chains.toml"), err));
    REQUIRE_MESSAGE(load_figure(s.file("person.toml"), read, poses, err), err);
    REQUIRE(poses.in_chains);
    CHECK(*poses.in_chains == hanging());
    person.kind = BodyKind::Lizard;
    REQUIRE(save_text(figure_toml(person), s.file("lizard.toml"), err));
    REQUIRE_MESSAGE(load_figure(s.file("lizard.toml"), read, poses, err), err);
    CHECK(read.kind == BodyKind::Lizard);
    CHECK_MESSAGE(poses.in_chains, "a lizard is a person here");
    CHECK(draw_figure(read, hanging(), 0) == draw_figure(prisoner(), hanging(), 0));
    CHECK(poses.stand == Pose{});
    CHECK(poses_toml(poses) == poses_toml(standing())); /* his own file says nothing of it */
    REQUIRE_MESSAGE(load_figure(s.file("spider.toml"), read, poses, err), err);
    CHECK_FALSE(poses.in_chains);

    REQUIRE(save_text("stand = 5\n", s.file("poses/in_chains.toml"), err));
    CHECK_FALSE(load_figure(s.file("person.toml"), read, poses, err));
    CHECK(err.find("in_chains.toml") != std::string::npos);
}

TEST_CASE("in chains there are two pictures, one from each side a wall lets him be seen from")
{
    const Figure he = prisoner();
    PoseSet poses = standing();

    CHECK(chained_pictures(poses).empty());
    CHECK(draw_chained(he, poses).empty());
    poses.in_chains = hanging();
    const PictureSet pictures = draw_chained(he, poses);

    REQUIRE(pictures.size() == 2);
    CHECK(pictures.at(FIRST_CHAINED) == draw_figure(he, hanging(), facing_yaw(DX_RIGHT)));
    CHECK(pictures.at(FIRST_CHAINED + 1) == draw_figure(he, hanging(), facing_yaw(DX_UP)));
    for (const SetPicture &p : set_pictures(poses)) {
        CHECK(p.offset < FIRST_CHAINED);
    }
}

TEST_CASE("the stage shows somebody in chains from the nearer of the two sides")
{
    int ways = 0;

    for (const int way : STAGE_FACINGS) {
        const std::vector<int> pictures = motion_pictures(STAGE_IN_CHAINS, way);
        const double off = std::abs(std::remainder(
                facing_yaw(CHAINED_FACINGS[(size_t)(pictures.at(0) - FIRST_CHAINED)]) - facing_yaw(way), 360));

        CHECK(pictures.size() == 1);
        CHECK(off <= 135);
        CHECK(has_facing(STAGE_IN_CHAINS, way) == (off == 0));
        ways += has_facing(STAGE_IN_CHAINS, way);
    }
    CHECK(ways == 2);
    CHECK(std::string(STAGE_MOTIONS[STAGE_IN_CHAINS].name) == "In chains");
}

TEST_CASE("an arm in front of the body goes around it, not through it")
{
    const Figure he = stout();

    for (const Side side : {Side::Right, Side::Left}) {
        const Skeleton before = place_bones(he.body, folded(side));
        const Side other = side == Side::Right ? Side::Left : Side::Right;
        Skeleton after = before;

        CAPTURE((int)side);
        CHECK(arm_in_body(he, before, side) > 2);
        CHECK(arm_in_body(he, before, other) == 0);
        clear_arms(after, he);
        CHECK(arm_in_body(he, after, side) < 0.5);
        /* it is turned at the shoulder, as it is */
        CHECK(length(after.bone(Bone::UpperArm, side).from - before.bone(Bone::UpperArm, side).from) < 1e-9);
        CHECK(dot(after.bone(Bone::UpperArm, side).along, after.bone(Bone::Forearm, side).along) ==
              doctest::Approx(dot(before.bone(Bone::UpperArm, side).along, before.bone(Bone::Forearm, side).along)));
        CHECK(length(after.bone(Bone::UpperArm, side).point(100) - after.bone(Bone::Forearm, side).from) < 1e-9);
        CHECK(length(after.bone(Bone::Forearm, side).from - before.bone(Bone::Forearm, side).from) > 1);
        /* the other one stays where it is */
        CHECK(length(after.bone(Bone::Hand, other).from - before.bone(Bone::Hand, other).from) == 0);
    }
}

TEST_CASE("what he holds goes with the arm and points where it did")
{
    const Figure he = stout();
    const Skeleton before = place_bones(he.body, folded(Side::Right));
    Skeleton after = before;
    const auto in_hand = [](const Skeleton &s) {
        return length(s.bone(Bone::Weapon, Side::Right).from - s.bone(Bone::Hand, Side::Right).from);
    };

    clear_arms(after, he);
    CHECK(length(after.bone(Bone::Weapon, Side::Right).from - before.bone(Bone::Weapon, Side::Right).from) > 1);
    CHECK(in_hand(after) == doctest::Approx(in_hand(before)));
    CHECK(length(after.bone(Bone::Weapon, Side::Right).along - before.bone(Bone::Weapon, Side::Right).along) == 0);
}

TEST_CASE("an arm that is beside the body stays, and so does one before a cloak only")
{
    Figure he = stout();
    Skeleton beside = place_bones(he.body, {}), before_cloak = place_bones(he.body, folded(Side::Right));
    const Skeleton was = beside, folded_was = before_cloak;
    const auto moved = [](const Skeleton &a, const Skeleton &b) {
        return length(a.bone(Bone::Hand, Side::Right).from - b.bone(Bone::Hand, Side::Right).from) > 0;
    };

    clear_arms(beside, he);
    CHECK_FALSE(moved(beside, was));
    he.parts[0].worn_at = Place::Back;
    clear_arms(before_cloak, he);
    CHECK_FALSE(moved(before_cloak, folded_was));
    he.parts[0].worn_at = Place::Top;
    clear_arms(before_cloak, he);
    CHECK(moved(before_cloak, folded_was));
}

TEST_CASE("he is drawn with his arms out of his body")
{
    const Figure he = stout();
    const Skeleton skeleton = [&he] {
        Skeleton s = place_bones(he.body, folded(Side::Right));

        clear_arms(s, he);
        return s;
    }();
    Figure hand = he;

    std::erase_if(hand.parts, [](const Part &p) { return p.name != "Hand"; });
    /* without a trunk nothing is in its way */
    CHECK(length(middle_of(figure_surface(hand, folded(Side::Right), {})) -
                 (skeleton.bone(Bone::Hand, Side::Right).point(50) + skeleton.bone(Bone::Hand, Side::Left).point(50)) *
                         0.5) > 0.5);
    const Surface all = figure_surface(he, folded(Side::Right), {});
    double nearest = 1000;

    for (const Surface::Corner &c : all.corners) {
        nearest = std::min(nearest, length(c.at - skeleton.bone(Bone::Hand, Side::Right).point(100)));
    }
    CHECK(nearest < 1.5);
}

TEST_CASE("a shoulder piece stays on the shoulder when the arm is raised")
{
    Figure f = plain_figure({tube("Pad", Bone::UpperArm, Side::Right, -5, 5, 1)});
    Pose raised, level;

    raised.right_arm_out = 150;
    level.right_arm_out = 90;
    f.parts[0].shift_out = -2; /* towards the neck */
    f.parts[0].place = Place::Shoulders;
    f.worn = {{Place::Shoulders, "Pad", {}, {}}};
    Figure sleeve = f;

    sleeve.parts[0].place = Place::Top;
    sleeve.worn = {{Place::Top, "Sleeve", {}, {}}};
    const Vec3 joint = place_bones(f.body, {}).bone(Bone::UpperArm, Side::Right).from; /* his right is at y below 0 */

    CHECK(length(middle_of(figure_surface(f, {}, {})) - middle_of(figure_surface(sleeve, {}, {}))) < 1e-9);
    CHECK(middle_of(figure_surface(f, {}, {})).y == doctest::Approx(joint.y + 2));
    CHECK(middle_of(figure_surface(sleeve, raised, {})).y <
          joint.y - 1); /* what goes with the arm comes out below it */
    for (const Pose &p : {raised, level}) {
        const Vec3 pad = middle_of(figure_surface(f, p, {}));

        CHECK(pad.y > joint.y + 2);
        CHECK(pad.z > joint.z - 1);
    }
}

TEST_CASE("the muscle of a shoulder does not come out at the armpit when the arm is raised to the side")
{
    const auto lowest =
            [](Place place, double out,
               double ahead) { /* below the joint, in pixels */
                               Figure f = plain_figure({tube("Muscle", Bone::UpperArm, Side::Right, -50, 50, 1)});
                               Pose p;

                               f.parts[0].place = place;
                               if (place != Place::Body) {
                                   f.worn = {{place, "Sleeve", {}, {}}};
                               }
                               p.right_arm_out = out;
                               p.right_arm = ahead;
                               const Vec3 joint = place_bones(f.body, p).bone(Bone::UpperArm, Side::Right).from;
                               double least = 1000;

                               for (const Surface::Corner &c : figure_surface(f, p, {}).corners) {
                                   least = std::min(least, c.at.z - joint.z);
                               }
                               return -least;
            };

    CHECK_MESSAGE(lowest(Place::Top, 150, 0) > 2, "a sleeve goes with the arm");
    CHECK(lowest(Place::Body, 150, 0) < 0);
    CHECK(lowest(Place::Body, 20, 0) == doctest::Approx(lowest(Place::Top, 20, 0)));
    CHECK_MESSAGE(lowest(Place::Body, 0, 150) == doctest::Approx(lowest(Place::Top, 0, 150)), "it is seen behind him");
}

TEST_CASE("the pictures being worked on have those in chains too")
{
    Scratch s;
    Document document;
    Pictures pictures;
    std::string err;
    PoseSet file = PoseSet::still(hanging());

    file.name = "In chains";
    std::filesystem::create_directories(s.dir / "poses");
    REQUIRE(save_text(poses_toml(standing()), s.file("poses/test.toml"), err));
    REQUIRE(save_text(poses_toml(file), s.file("poses/in_chains.toml"), err));
    REQUIRE(save_text(figure_toml(prisoner()), s.file("he.toml"), err));
    REQUIRE_MESSAGE(document.open(s.file("he.toml"), err), err);
    pictures.follow(document);
    CHECK(pictures.at(FIRST_CHAINED + 1) == draw_figure(document.figure(), hanging(), facing_yaw(DX_UP)));
    CHECK(pictures.at(0) == draw_figure(document.figure(), {}, facing_yaw(DX_UP)));
}
