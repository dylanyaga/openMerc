/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What an arm goes around: whatever he wears, beside him, before him and above his shoulders. */
#include "figures_test.h"

#include "figure/clear_arms.h"
#include "figure/skeleton.h"

namespace {

/* round, as thick from one place on the bone to the other */
Part tube(const std::string &name, Bone bone, Side side, double from, double to, double radius,
          Place worn_at = Place::Body)
{
    Part p;

    p.name = name;
    p.bone = bone;
    p.side = side;
    p.worn_at = worn_at;
    p.rings = {{from, radius, radius, radius}, {to, radius, radius, radius}};
    return p;
}

/* arms a pixel thick to each side, and this */
Figure with(std::vector<Part> parts)
{
    for (const Bone b : {Bone::UpperArm, Bone::Forearm, Bone::Hand}) {
        parts.push_back(tube("Arm", b, Side::Both, 0, 100, 1));
    }
    return plain_figure(std::move(parts));
}

/* how far from the pose the left hand is, and how far to the left of him */
struct Moved {
    double by = 0, aside = 0, ahead = 0;
};

Moved moved(const Figure &f, const Pose &pose, Side side = Side::Left)
{
    const Skeleton was = place_bones(f.body, pose);
    Skeleton is = was;

    clear_arms(is, f);
    const Vec3 d = is.bone(Bone::Hand, side).from - was.bone(Bone::Hand, side).from;
    const PlacedBone &torso = was.bone(Bone::Torso, side);

    return {length(d), dot(d, torso.out), dot(d, torso.front)};
}

/* how far from the middle of his trunk the hand is to the side */
double hand_aside(const Figure &f, const Pose &pose)
{
    const Skeleton s = place_bones(f.body, pose);

    return dot(s.bone(Bone::Hand, Side::Left).point(50) - s.bone(Bone::Hips, Side::Left).from,
               s.bone(Bone::Hips, Side::Left).out);
}

const Pose HANGING;

Pose raised()
{
    Pose p;

    p.left_arm = 180;
    p.left_arm_out = 15;
    return p;
}

} // namespace

TEST_CASE("an arm beside a wide trunk hangs beside it, not in it")
{
    const double aside = hand_aside(with({}), HANGING);
    /* the hand is so far from the middle: a trunk that ends a little before, and one that has half the hand in it */
    const Figure slim = with({tube("Trunk", Bone::Hips, Side::Middle, -100, 100, aside - 0.8)});
    const Figure wide = with({tube("Trunk", Bone::Hips, Side::Middle, -100, 100, aside + 1)});

    CHECK(arm_in_body(slim, place_bones(slim.body, HANGING), Side::Left) == 0);
    CHECK_MESSAGE(moved(slim, HANGING).by == 0, "it lies on him");
    CHECK(arm_in_body(wide, place_bones(wide.body, HANGING), Side::Left) > 1);

    const Moved out = moved(wide, HANGING);

    CHECK(out.aside > 1);
    CHECK_MESSAGE(out.aside < 3.5, "no farther than it takes");
    CHECK(std::abs(out.ahead) < 0.5);
    Skeleton after = place_bones(wide.body, HANGING);

    clear_arms(after, wide);
    CHECK(arm_in_body(wide, after, Side::Left) == 0);
}

TEST_CASE("an arm is as thick as it is on the side that is towards him")
{
    const double aside = hand_aside(with({}), HANGING);
    Figure he = with({tube("Trunk", Bone::Hips, Side::Middle, -100, 100, aside - 1.5)});

    CHECK(moved(he, HANGING).by == 0);
    he.parts.push_back(tube("Glove", Bone::Hand, Side::Both, 0, 100, 1));
    he.parts.back().rings[0].fore = he.parts.back().rings[1].fore = 4;
    CHECK_MESSAGE(moved(he, HANGING).by == 0, "thick to the front only");
    he.parts.back().shift_out = -2.5;
    CHECK_MESSAGE(moved(he, HANGING).by > 0.5, "thick on the inside");
}

TEST_CASE("before him an arm has to be clear of him, beside him and behind him it may sink in a little")
{
    Figure he = plain_figure(
            {tube("Trunk", Bone::Hips, Side::Middle, -100, 100, 4), tube("Hand", Bone::Hand, Side::Both, 0, 100, 1)});
    const auto in = [&he](double arm) {
        Pose p;

        p.left_arm = arm;
        return arm_in_body(he, place_bones(he.body, p), Side::Left);
    };
    const auto rings = [&he](double Ring::*to, double by) {
        for (Ring &r : he.parts[0].rings) {
            r.*to = by;
        }
    };

    /* beside him the hand is as deep in him as it is thick, but for what is not seen and what may lie on him */
    rings(&Ring::wide, hand_aside(with({}), HANGING));
    CHECK(in(0) == doctest::Approx(0.4).epsilon(0.25));
    /* as far before him as behind him */
    rings(&Ring::wide, 20);
    CHECK(in(10) > 1);
    CHECK(in(10) > in(-10) + 0.15);
    CHECK(in(10) < in(-10) + 0.3);
    /* his back is flat */
    rings(&Ring::back, 0.5);
    CHECK(in(10) > 1);
    CHECK(in(-10) == 0);
}

TEST_CASE("an arm goes around a part there where it is")
{
    const double aside = hand_aside(with({}), HANGING);
    Figure he = with({tube("Trunk", Bone::Hips, Side::Middle, -100, 100, aside - 1.5)});
    const auto in = [&he](Side side) {
        return arm_in_body(he, place_bones(he.body, HANGING), side);
    };

    CHECK(in(Side::Left) == 0);
    CHECK(in(Side::Right) == 0);
    /* a part in the middle of him has his right for "out" */
    he.parts[0].shift_out = 2;
    CHECK(in(Side::Left) == 0);
    CHECK(in(Side::Right) > 0.5);
    he.parts[0].shift_out = -2;
    CHECK(in(Side::Left) > 0.5);
    CHECK(in(Side::Right) == 0);
    /* a belly far before his hands, and the same one as far back as they are */
    he.parts[0] = tube("Belly", Bone::Hips, Side::Middle, -100, 100, aside);
    he.parts[0].shift_front = 0;
    CHECK(in(Side::Left) > 0.2);
    he.parts[0].shift_front = 5;
    CHECK(in(Side::Left) == 0);
}

TEST_CASE("a raised arm is kept off the head from the shoulder on")
{
    Pose up;

    up.left_arm = 180;
    const auto in = [&up](Bone bone) {
        const Figure he = plain_figure(
                {tube("Ear guard", bone, Side::Middle, bone == Bone::Head ? 0 : 60, bone == Bone::Head ? 25 : 130, 5.5),
                 tube("Arm", Bone::UpperArm, Side::Both, 0, 60, 1)});

        return arm_in_body(he, place_bones(he.body, up), Side::Left);
    };

    CHECK(in(Bone::Head) > 0.5);
    CHECK_MESSAGE(in(Bone::Torso) == 0, "it is joined to his trunk there");
}

TEST_CASE("the side of a hand that is towards him counts")
{
    const auto in = [](double arm, double fore, double back) {
        Pose p;
        Part trunk = tube("Trunk", Bone::Hips, Side::Middle, -100, 100, 4);
        Part hand = tube("Hand", Bone::Hand, Side::Both, 0, 100, 1);

        p.left_arm = arm;
        for (size_t i = 0; i < 2; i++) {
            trunk.rings[i].wide = 20;
            hand.rings[i].fore = fore;
            hand.rings[i].back = back;
        }
        const Figure he = plain_figure({trunk, hand});

        return arm_in_body(he, place_bones(he.body, p), Side::Left);
    };

    CHECK(in(10, 1, 3) > in(10, 1, 1) + 0.5);
    CHECK(in(10, 3, 1) == doctest::Approx(in(10, 1, 1)));
    CHECK(in(-10, 3, 1) > in(-10, 1, 1) + 0.4);
    CHECK(in(-10, 1, 3) == doctest::Approx(in(-10, 1, 1)));
}

TEST_CASE("an arm is not turned farther for a few hundredths of a pixel")
{
    const Figure he = with({tube("Trunk", Bone::Hips, Side::Middle, -100, 180, 7)});
    Skeleton after = place_bones(he.body, HANGING);

    CHECK(arm_in_body(he, after, Side::Left) > 2);
    clear_arms(after, he);
    CHECK(arm_in_body(he, after, Side::Left) > 0);
    CHECK(arm_in_body(he, after, Side::Left) < 0.05);
}

TEST_CASE("hanging cloth is in an arm's way as far as it reaches, a cloak and the points of a skirt are not")
{
    const double aside = hand_aside(with({}), HANGING);
    Figure he = with({tube("Skirt", Bone::Hips, Side::Middle, -100, 0, aside + 1)});
    Part &skirt = he.parts[0];

    skirt.hang = Hang::Closed;
    CHECK(moved(he, HANGING).aside > 1);
    skirt.worn_at = Place::Back;
    CHECK(moved(he, HANGING).by == 0);
    skirt.worn_at = Place::Top;
    skirt.hang = Hang::Flap;
    CHECK(moved(he, HANGING).by == 0);
}

TEST_CASE("a raised arm goes beside the head and the hat; hair and a beard give way")
{
    const Pose up = raised();
    const auto with_hat = [](Place place) {
        return with({tube("Hat", Bone::Head, Side::Middle, 0, 200, 4, place)});
    };
    const Figure hatted = with_hat(Place::Hat);

    CHECK(arm_in_body(hatted, place_bones(hatted.body, up), Side::Left) > 1);
    CHECK(moved(hatted, up).aside > 1);
    CHECK(moved(with_hat(Place::Body), up).aside > 1);
    CHECK(moved(with_hat(Place::Hair), up).by == 0);
    CHECK(moved(with_hat(Place::Beard), up).by == 0);
    Skeleton after = place_bones(hatted.body, up);

    clear_arms(after, hatted);
    CHECK(arm_in_body(hatted, after, Side::Left) < 0.1);
}

TEST_CASE("a hand goes around a leg, and farther if a skirt is over it")
{
    Pose knee_up;

    knee_up.left_leg = 60;
    knee_up.left_knee = 60;
    knee_up.left_arm = 25;
    const Part thigh = tube("Thigh", Bone::Thigh, Side::Both, 0, 100, 3.5);
    const Figure legs = with({thigh});
    Part skirt = tube("Skirt", Bone::Hips, Side::Middle, -100, 0, 0.1);

    skirt.hang = Hang::Closed;
    const Figure skirted = with({thigh, skirt});
    const double in = arm_in_body(legs, place_bones(legs.body, knee_up), Side::Left);

    CHECK(in > 0.5);
    CHECK(moved(legs, knee_up).by > 0.5);
    CHECK(arm_in_body(skirted, place_bones(skirted.body, knee_up), Side::Left) == doctest::Approx(in + 0.6));
    skirt.rings[0].at = -5; /* it ends above the leg */
    const Figure short_one = with({thigh, skirt});

    CHECK(arm_in_body(short_one, place_bones(short_one.body, knee_up), Side::Left) == doctest::Approx(in));
    skirt.rings[0].at = -100;
    skirt.hang = Hang::Open;
    skirt.worn_at = Place::Back;
    const Figure cloaked = with({thigh, skirt});

    CHECK(arm_in_body(cloaked, place_bones(cloaked.body, knee_up), Side::Left) == doctest::Approx(in));
}

TEST_CASE("an arm is not led out of him so that what it holds goes into him")
{
    /* a bent arm behind him, and a blade across his back */
    Pose fold;

    fold.right_arm = -15;
    fold.right_arm_turn = -90;
    fold.right_elbow = 75;
    fold.weapon = 120;
    fold.weapon_out = -60;
    const Figure empty = with({tube("Trunk", Bone::Hips, Side::Middle, -100, 200, 6)});
    Figure armed = empty;

    armed.parts.push_back(tube("Blade", Bone::Weapon, Side::Right, 0, 100, 0.5));
    const auto deepest = [&armed](const Skeleton &s) {
        const PlacedBone &hips = s.bone(Bone::Hips, Side::Right), &blade = s.bone(Bone::Weapon, Side::Right);
        double nearest = 1000;

        for (int at = 0; at <= 100; at += 5) {
            const Vec3 d = blade.point(at) - hips.from;

            nearest = std::min(nearest, std::hypot(dot(d, hips.front), dot(d, hips.out)));
        }
        return 6 - nearest;
    };
    const Skeleton was = place_bones(armed.body, fold);
    Skeleton freely = was, held = was;

    clear_arms(freely, empty);
    clear_arms(held, armed);
    CHECK(deepest(freely) > deepest(was) + 2);
    CHECK(deepest(held) < deepest(was) + 0.1);
    CHECK(arm_in_body(armed, held, Side::Right) < 0.1);
    /* what is in the other hand is nothing to this arm */
    armed.parts.back().side = Side::Left;
    held = was;
    clear_arms(held, armed);
    CHECK(length(held.bone(Bone::Hand, Side::Right).from - freely.bone(Bone::Hand, Side::Right).from) == 0);
}

TEST_CASE("what he holds is as thick as it is: the head of an axe stays out of him, not only its middle")
{
    Pose fold;

    fold.right_arm = -45;
    fold.right_arm_turn = -60;
    fold.right_elbow = 120;
    fold.weapon_out = 30;
    /* how near the middle of the head gets to him */
    const auto from_him = [&fold](double thick) {
        const Figure he = with({tube("Trunk", Bone::Hips, Side::Middle, -100, 200, 6),
                                tube("Axe head", Bone::Weapon, Side::Right, 60, 100, thick)});
        Skeleton s = place_bones(he.body, fold);
        const PlacedBone &hips = s.bone(Bone::Hips, Side::Right), &axe = s.bone(Bone::Weapon, Side::Right);
        double nearest = 1000;

        clear_arms(s, he);
        for (int at = 60; at <= 100; at += 5) {
            const Vec3 d = axe.point(at) - hips.from;

            nearest = std::min(nearest, std::hypot(dot(d, hips.front), dot(d, hips.out)) - 6);
        }
        return nearest;
    };

    CHECK(from_him(0.01) < 1);
    CHECK(from_him(3) > 3);
}
