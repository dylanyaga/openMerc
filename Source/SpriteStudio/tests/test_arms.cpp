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

#include <algorithm>
#include <vector>

#include "draw/character_set.h"
#include "figure/clear_arms.h"
#include "figure/skeleton.h"
#include "figure/surface.h"
#include "figure/worn.h"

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

namespace {

/* how far his left hand is moved in each picture, from where the pose has it */
struct Swing {
    std::vector<Vec3> moved;
    double deepest = 0; /* that an arm is in him still */
};

Swing swing(const Figure &f, const std::vector<Pose> &poses, const std::vector<ArmTurns> &starts)
{
    Swing out;

    for (size_t i = 0; i < poses.size(); i++) {
        const Skeleton was = place_bones(f.body, poses[i]);
        Skeleton is = was;

        clear_arms(is, f, starts[i]);
        out.moved.push_back(is.bone(Bone::Hand, Side::Left).from - was.bone(Bone::Hand, Side::Left).from);
        out.deepest = std::max(out.deepest, arm_in_body(f, is, Side::Left));
    }
    return out;
}

Swing one_by_one(const Figure &f, const std::vector<Pose> &poses)
{
    return swing(f, poses, std::vector<ArmTurns>(poses.size()));
}

Swing together(const Figure &f, const std::vector<Pose> &poses, bool ring = false)
{
    return swing(f, poses, arms_in_motion(f, poses, ring));
}

/* the farthest it jumps from one picture to the next */
double jump(const Swing &s)
{
    double most = 0;

    for (size_t i = 0; i + 1 < s.moved.size(); i++) {
        most = std::max(most, length(s.moved[i + 1] - s.moved[i]));
    }
    return most;
}

/* his raised left hand in each picture: the larger the angle, the farther over his head */
std::vector<Pose> over_head(const std::vector<double> &angles)
{
    std::vector<Pose> out;

    for (const double angle : angles) {
        out.push_back(raised());
        out.back().left_arm_out = angle;
    }
    return out;
}

/* he waves, and only in the middle his hand has to go around his hat */
std::vector<Pose> wave()
{
    return over_head({-30, -20, -8, 0, 14, 2, -12, -30});
}

Figure in_a_hat()
{
    return with({tube("Hat", Bone::Head, Side::Middle, 0, 200, 4, Place::Hat)});
}

} // namespace

TEST_CASE("an arm that has to go around him in one picture does not jump there from the picture before")
{
    const Figure he = in_a_hat();
    const Swing alone = one_by_one(he, wave()), all = together(he, wave());

    CHECK(jump(alone) > 3);
    CHECK(jump(all) < 0.6 * jump(alone));
    CHECK_MESSAGE(all.deepest < 0.1, "and it still goes around him");
}

TEST_CASE("an arm goes around him on the same side in all pictures of a motion")
{
    const Figure he = in_a_hat();
    const std::vector<Pose> poses =
            over_head({35, 40, 35, 40, 35, 40, 35, 40}); /* by itself one goes left, one right */
    const Swing alone = one_by_one(he, poses), all = together(he, poses);

    CHECK(jump(alone) > 15);
    CHECK(jump(all) < 5);
    CHECK(all.deepest < 0.1);
}

TEST_CASE("where no arm is in the way, or every picture is the same, a motion is as its pictures are by themselves")
{
    const Figure slim = with({}), he = in_a_hat();

    for (const Vec3 &v : together(slim, wave()).moved) {
        CHECK(length(v) == 0);
    }
    const Pose up = raised();
    const std::vector<Pose> still(5, up);
    const Swing alone = one_by_one(he, still), all = together(he, still);

    CHECK(length(alone.moved[0]) > 0.5);
    for (size_t i = 0; i < still.size(); i++) {
        CHECK(length(all.moved[i] - alone.moved[i]) < 0.1);
    }
    CHECK(arms_in_motion(he, {up}, true) == std::vector<ArmTurns>(1));
    CHECK(arms_in_motion(he, {}, true).empty());
}

TEST_CASE("only in a walk the last picture and the first go along with each other")
{
    const Figure he = in_a_hat();
    std::vector<Pose> last_only(12, HANGING);

    last_only.back() = raised();
    CHECK(length(arms_in_motion(he, last_only, false).front()[1]) == 0);
    CHECK(length(arms_in_motion(he, last_only, true).front()[1]) > 0.5);
    std::ranges::reverse(last_only);
    CHECK(length(arms_in_motion(he, last_only, false).back()[1]) == 0);
    CHECK(length(arms_in_motion(he, last_only, true).back()[1]) > 0.5);
}

TEST_CASE("an arm is turned from where it is told to start, and no farther if it is clear of him there")
{
    const Figure he = in_a_hat();
    const Pose up = raised();
    const auto turned_from = [&](const ArmTurns &start) {
        Skeleton s = place_bones(he.body, up);

        return clear_arms(s, he, start);
    };
    const ArmTurns by_itself = turned_from({});

    CHECK(length(by_itself[0]) == 0);
    CHECK(length(by_itself[1]) > 1);
    CHECK_MESSAGE(turned_from(by_itself) == by_itself, "there it is clear");
    const ArmTurns half = {Vec3{}, by_itself[1] * 0.5}, from_half = turned_from(half);

    CHECK(length(from_half[1]) > length(half[1]) + 0.5);
    CHECK(turned_from({Vec3{0, 0, 7}, by_itself[1]})[0] == Vec3{0, 0, 7});
}

TEST_CASE("the pictures of a set are drawn with the arms of their motion")
{
    Figure he = in_a_hat();
    PoseSet s = standing();
    const std::vector<Pose> frames = wave();

    he.shape[(size_t)Shape::Head] = 130; /* his arms go around him as he is seen */
    const Figure seen = as_seen(he);

    std::ranges::copy(frames, s.walk.begin());
    std::ranges::copy(frames, s.actions[5].begin());
    const std::vector<ArmTurns> walk = arms_in_motion(seen, frames, true), action = arms_in_motion(seen, frames, false);
    const PictureSet drawn = draw_set(he, s);
    int wrong = 0, differ = 0;

    for (const SetPicture &p : set_pictures(s)) {
        const auto frame = (size_t)p.frame;
        const ArmTurns start = p.motion == std::string("walk")   ? walk[frame]
                               : p.motion == std::string("wave") ? action[frame]
                                                                 : ArmTurns{};

        wrong += drawn.at(p.offset) != draw_surface(figure_surface(he, p.pose, {}, start), p.yaw);
        differ += drawn.at(p.offset) != draw_figure(he, p.pose, p.yaw);
    }
    CHECK(wrong == 0);
    CHECK(differ > 20);
}
