/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Comparing with the game's pictures, the search, and what a fit may change. */
#include "figures_test.h"

#include <SDL3/SDL_surface.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <numbers>
#include <set>

#include "draw/parallel.h"
#include "figure/skeleton.h"
#include "fit/compare.h"
#include "fit/fit.h"
#include "fit/search.h"
#include "Common/tests/sprite_folder.h"

namespace {

/* solid in the columns from..to of the first row, in one grey */
Picture bar(int from, int to, uint8_t grey)
{
    Picture p;

    for (int x = from; x <= to; x++) {
        uint8_t *at = &p.rgba[(size_t)x * 4];

        at[0] = at[1] = at[2] = grey;
        at[3] = 255;
    }
    return p;
}

/* two balls that look different from every side */
Figure two_balls()
{
    Figure f = plain_figure({ball(Bone::Torso, Side::Middle, 80, 6, 0), ball(Bone::Hips, Side::Middle, 0, 4, 1)});

    f.parts[1].shift_front = 6;
    return f;
}

} // namespace

TEST_CASE("likeness counts the shared pixels, those of either, and how far the colours are apart")
{
    const Likeness l = compare(bar(0, 9, 0), bar(5, 14, 255));

    CHECK(l.shared == 5);
    CHECK(l.either == 15);
    CHECK(l.overlap() == doctest::Approx(1.0 / 3));
    CHECK(l.colour() == doctest::Approx(1)); /* black and white */
    CHECK(compare(bar(0, 9, 0), bar(0, 9, 51)).colour() == doctest::Approx(0.2));

    const Likeness same = compare(bar(3, 8, 90), bar(3, 8, 90)), apart = compare(bar(0, 3, 9), bar(4, 7, 9));

    CHECK(same.overlap() == 1);
    CHECK(same.colour() == 0);
    CHECK(apart.overlap() == 0);
    CHECK(apart.colour() == 0);
    CHECK(compare({}, {}).overlap() == 1);
}

TEST_CASE("resemblance falls with a different outline and with different colours")
{
    CHECK(resemblance(bar(0, 9, 50), bar(0, 9, 50)) == 1);
    CHECK(resemblance({}, {}) == 1);
    CHECK(resemblance(bar(0, 9, 50), bar(0, 4, 50)) == doctest::Approx(0.5));
    CHECK(resemblance(bar(0, 9, 0), bar(0, 9, 255)) == 0);
    const double near = resemblance(bar(0, 9, 50), bar(0, 9, 60)), far = resemblance(bar(0, 9, 50), bar(0, 9, 90));

    CHECK(near < 1);
    CHECK(far < near);
    CHECK(far > 0);
}

TEST_CASE("the game's pictures of a character are read by its name")
{
    const Scratch s;
    const PictureSet set = draw_set(two_balls(), PoseSet::still({}));
    PictureSet back;
    std::string err;

    CHECK_FALSE(load_original(s.file("nowhere"), "characters/one", back, err));
    CHECK_FALSE(err.empty());
    REQUIRE(save_png(set.at(0), new_sprite(s.dir, "characters/one/stand/up"), err));
    REQUIRE(save_png(set.at(0), new_sprite(s.dir, "things/lamp"), err));
    for (const std::string no : {"characters/two", "things/lamp"}) {
        CHECK_FALSE(load_original(s.dir.string(), no, back, err));
        CHECK(err == "There is no " + no + " in " + s.dir.string());
    }
    std::filesystem::create_directories(s.dir / "characters/one/skill");
    REQUIRE(save_png(set.at(447), s.file("characters/one/skill/right.8.png"), err));
    SDL_Surface *small = SDL_CreateSurface(32, 64, SDL_PIXELFORMAT_RGBA32);

    REQUIRE(small);
    REQUIRE(SDL_SavePNG(small, s.file("characters/one/stand/down.png").c_str()));
    SDL_DestroySurface(small);
    REQUIRE_MESSAGE(load_original(s.dir.string(), "characters/one", back, err), err);
    CHECK(back == PictureSet{{0, set.at(0)}, {447, set.at(447)}});
}

TEST_CASE("the comparison tells each motion both have, and the worst picture")
{
    PictureSet a, b;

    a[0] = b[0] = a[64] = b[64] = a[65] = bar(0, 9, 100);
    b[65] = bar(0, 4, 100);
    a[192] = bar(0, 9, 100); /* the copy has no attack */
    const std::string text = comparison(a, b);

    CHECK(text.find("stand                 1    1.000   1.000") != std::string::npos);
    CHECK(text.find("walk                  2    0.750   0.500 (65)") != std::string::npos);
    CHECK(text.find("all                   3    0.833   0.500 (65)") != std::string::npos);
    CHECK(text.find("attack") == std::string::npos);
}

TEST_CASE("a sheet has the originals above the copies")
{
    const Scratch s;
    PictureSet a, b;
    std::string err;

    a[8] = bar(0, 0, 200);
    b[8] = bar(1, 1, 90);
    CHECK_FALSE(save_sheet(a, b, "dance", s.file("a.png"), err));
    CHECK(err == "Unknown motion: dance");
    REQUIRE_MESSAGE(save_sheet(a, b, "stand", s.file("a.png"), err), err);
    SDL_Surface *p = SDL_LoadPNG(s.file("a.png").c_str());

    REQUIRE(p);
    const auto red = [p](int x, int y) {
        uint8_t r = 0, g = 0, blue = 0, alpha = 0;

        SDL_ReadSurfacePixel(p, x, y, &r, &g, &blue, &alpha);
        return (int)r;
    };

    CHECK(p->w == 8 * 256);
    CHECK(p->h == 2 * 256);
    CHECK(red(256, 0) == 200); /* the second picture of the motion, four times as large */
    CHECK(red(259, 3) == 200);
    CHECK(red(260, 0) == 120);
    CHECK(red(260, 256) == 90);
    CHECK(red(256, 256) == 120);
    SDL_DestroySurface(p);
}

TEST_CASE("the search finds the best values, within their limits, and the same ones each time")
{
    /* a hill with one steep and one gentle side */
    const auto hill = [](const std::vector<double> &v) {
        return -std::pow(v[0] - 3, 2) * 100 - std::pow(v[1] + 20, 2) * 0.01 - std::pow(v[2] - 9, 2);
    };
    const std::vector<SearchValue> values = {{0, 2, -100, 100}, {0, 10, -100, 100}, {0, 2, -5, 5}};
    const SearchOptions options = {.rounds = 80, .tries = 20, .workers = 4, .seed = 3};
    const Found found = search(values, hill, options);

    CHECK(found.values[0] == doctest::Approx(3).epsilon(0.02));
    CHECK(found.values[1] == doctest::Approx(-20).epsilon(0.1));
    CHECK(found.values[2] == doctest::Approx(5));
    CHECK(found.score == hill(found.values));
    CHECK(search(values, hill, options).values == found.values);
}

TEST_CASE("the search never ends worse than it began")
{
    std::atomic<int> calls = 0;
    const auto top = [&calls](const std::vector<double> &v) {
        calls++;
        return v[0] == 7 ? 1.0 : 0.0; /* only the start is any good */
    };
    const Found found = search({{7, 1, 0, 10}}, top, {.rounds = 5, .tries = 8, .workers = 2});

    CHECK(found.values == std::vector<double>{7});
    CHECK(found.score == 1);
    CHECK(calls == 1 + 5 * 8);
    CHECK(search({}, [](const std::vector<double> &) { return 4.0; }, {}).score == 4);
}

TEST_CASE("each knob is a value of its own, and its usual value lies within its limits")
{
    Subject s;

    s.figure = two_balls();
    s.figure.parts[1].side = Side::Both;
    std::vector<Knob> all = body_knobs();
    const auto add = [&all](const std::vector<Knob> &more) {
        all.insert(all.end(), more.begin(), more.end());
    };

    add(pose_knobs([](Subject &u) -> Pose & { return u.poses.walk[3]; }));
    add(part_knobs(s.figure, 0));
    add(part_knobs(s.figure, 1));
    add(material_knobs(0));
    add(material_knobs(1));
    add(light_knobs());
    std::set<const double *> places;

    for (const Knob &k : all) {
        const double &v = k.value(s);
        const bool within = v >= k.least && v <= k.most;

        CHECK_MESSAGE(within, k.name);
        CHECK(k.step > 0);
        places.insert(&v);
    }
    CHECK(places.size() == all.size());
    /* a part in the middle can't move outwards, one on both sides can */
    CHECK(part_knobs(s.figure, 1).size() == part_knobs(s.figure, 0).size() + 1);
    pose_knobs([](Subject &u) -> Pose & { return u.poses.walk[3]; })[0].value(s) = 12;
    CHECK(s.poses.walk[3].lean == 12);
    CHECK(s.poses.stand.lean == 0);
}

TEST_CASE("the standing pose is judged from sixteen different sides")
{
    const Subject s = {two_balls(), PoseSet::still({}), {}};
    const PictureSet all = draw_set(s.figure, s.poses);
    const Judge judge = judge_stand(all);
    std::set<long> ways;

    for (const SetPicture &p : set_pictures(s.poses)) {
        if (std::ranges::count(judge.offsets, p.offset)) {
            ways.insert(std::lround(std::remainder(p.yaw * 10, 3600)));
        }
    }
    CHECK(judge.offsets.size() == 16);
    CHECK(ways.size() == 16);
    CHECK(judge(s) > 0.9); /* it draws a little coarser than the set was drawn */
    CHECK(judge_stand({{8, all.at(8)}}).offsets == std::vector<int>{8});
}

TEST_CASE("each picture is judged by its own pose")
{
    Subject s = {two_balls(), PoseSet::still({}), {}};

    s.poses.walk[1].lean = 60;
    s.poses.walk[2].lean = -60;
    const PictureSet all = draw_set(s.figure, s.poses);

    CHECK(Judge{all, {0, 64, 65, 66, 67}}(s) > 0.9);
    std::swap(s.poses.walk[1], s.poses.walk[2]);
    CHECK(Judge{all, {0, 64, 65, 66, 67}}(s) < 0.8);
    CHECK(Judge{all, {0, 64, 67}}(s) > 0.9);
    CHECK(Judge{all, {}}(s) == 0);
}

TEST_CASE("a figure that is a little off finds its way back")
{
    const Subject right = {two_balls(), PoseSet::still({}), {}};
    const PictureSet original = draw_set(right.figure, right.poses);
    const Judge judge = judge_stand(original);
    Subject s = right;

    s.figure.body.torso += 3;
    s.poses.stand.lean = 15;
    std::vector<Knob> knobs;

    for (const Knob &k : body_knobs()) {
        if (k.name == "torso") {
            knobs.push_back(k);
        }
    }
    for (const Knob &k : pose_knobs([](Subject &u) -> Pose & { return u.poses.stand; })) {
        if (k.name == "lean") {
            knobs.push_back(k);
        }
    }
    REQUIRE(knobs.size() == 2);
    const double before = judge(s), after = improve(s, knobs, judge, {.rounds = 12, .tries = 12, .workers = 4});

    CHECK(after > before + 0.1);
    CHECK(after == judge(s));
    CHECK(std::abs(s.figure.body.torso - right.figure.body.torso) < 0.6);
    CHECK(std::abs(s.poses.stand.lean) < 3);
    CHECK(s.figure.parts == right.figure.parts); /* only the knobs moved */
}

TEST_CASE("a frame of a motion is judged in all of its facings, a body by standing and walking")
{
    const PictureSet all = draw_set(two_balls(), PoseSet::still({}));

    CHECK(judge_frame(all, "walk", 3).offsets == std::vector<int>{67, 75, 83, 91, 99, 107, 115, 123});
    CHECK(judge_frame(all, "attack", 0).offsets == std::vector<int>{192, 200, 208, 216});
    CHECK(judge_frame(all, "pick_up", 7).offsets == std::vector<int>{231, 239, 247, 255});
    CHECK(judge_frame({{75, all.at(75)}}, "walk", 3).offsets == std::vector<int>{75});
    CHECK(judge_body(all).offsets.size() == 16 + 4 * 8);
    const std::vector<int> look = judge_look(all).offsets;

    CHECK(look.size() == 8 + 2 * 8 + 8 * 4);
    for (const int offset : {0, 56, 65, 69, 121, 195, 443}) {
        CHECK_MESSAGE(std::ranges::count(look, offset) == 1, offset);
    }
}

TEST_CASE("what is searched for is held to where it is pulled")
{
    /* a ball looks the same however the torso is twisted: only the pull decides */
    Subject s = {plain_figure({ball(Bone::Torso, Side::Middle, 50, 6)}), PoseSet::still({}), {}};
    const PictureSet all = draw_set(s.figure, s.poses);
    const Judge judge{all, {0}};
    const std::vector<Knob> twist = {pose_knobs([](Subject &u) -> Pose & { return u.poses.stand; })[2]};
    const SearchOptions options = {.rounds = 25, .tries = 10, .workers = 4};

    REQUIRE(twist[0].name == "twist");
    improve(s, twist, judge, options, {{20}, 0.01});
    CHECK(s.poses.stand.twist == doctest::Approx(20).epsilon(0.05));

    /* a lenient pull lets what is seen decide where the other one bends it */
    Subject held = {two_balls(), PoseSet::still({}), {}}, free = held;
    const PictureSet upright = draw_set(held.figure, held.poses);
    const Judge sees = judge_stand(upright);
    const std::vector<Knob> lean = {pose_knobs([](Subject &u) -> Pose & { return u.poses.stand; })[0]};

    improve(held, lean, sees, options, {{60}, 0.03});
    improve(free, lean, sees, options, {{60}, 0.03, true});
    CHECK(held.poses.stand.lean > 10);
    CHECK(std::abs(free.poses.stand.lean) < 5);
}

TEST_CASE("a limb far from its place is found by throwing it about")
{
    const Figure f = plain_figure({ball(Bone::Torso, Side::Middle, 50, 5), ball(Bone::Hand, Side::Right, 50, 4, 1)});
    Subject right = {f, PoseSet::still({}), {}}, s = right;
    const auto hand = [](const Subject &of) {
        return place_bones({}, of.poses.stand).bone(Bone::Hand, Side::Right).from;
    };

    right.poses.stand.right_arm = 170;
    s.poses.stand.left_arm = 33;
    const PictureSet original = draw_set(right.figure, right.poses);
    const Judge judge = judge_stand(original);
    std::vector<Knob> arm;

    for (const Knob &k : pose_knobs([](Subject &u) -> Pose & { return u.poses.stand; })) {
        if (k.name == "right_arm" || k.name == "right_elbow") {
            arm.push_back(k);
        }
    }
    REQUIRE(arm.size() == 2);
    const auto thrown = [&](int tries, size_t keep) {
        return scatter(s, arm, judge, {.tries = tries, .workers = cores()}, keep);
    };
    const std::vector<Subject> best = thrown(200, 3);
    const Vec3 off = hand(best.at(0)) - hand(right);

    REQUIRE(best.size() == 3);
    CHECK(dot(off, off) < 4 * 4);
    CHECK(judge(best[0]) > judge(best[1]));
    CHECK(judge(best[1]) > judge(best[2]));
    CHECK(judge(best[2]) > judge(thrown(1, 3).at(0)));
    CHECK(best[0].poses.stand == thrown(200, 1).at(0).poses.stand);
    for (const Subject &b : thrown(200, 200)) {
        CHECK(b.poses.stand.right_elbow >= 0); /* its limit */
        CHECK(b.poses.stand.left_arm == 33);
    }
    CHECK(thrown(0, 3).empty());
}

TEST_CASE("of two poses that look the same the one with easily held arms is liked better, but in a walk")
{
    Subject s = {two_balls(), PoseSet::still({}), {}};
    const PictureSet all = draw_set(s.figure, s.poses);
    const Judge walk = judge_frame(all, "walk", 1), wave = judge_frame(all, "wave", 1);
    const double walks = walk(s), straight = wave(s);

    s.poses.walk[1].left_elbow = s.poses.actions[5][1].left_elbow = 40;
    CHECK(walk(s) == walks);
    const double left = wave(s);

    CHECK(left < straight);
    CHECK(left > straight - 0.02); /* what can be seen counts more */
    s.poses.actions[5][1].right_elbow = 40;
    CHECK(wave(s) == doctest::Approx(straight - 2 * (straight - left)));
    s.poses.actions[5][1] = {.left_arm = 160, .left_arm_out = 180, .left_arm_turn = 90};
    const double twisted = wave(s);

    s.poses.actions[5][1] = {.left_arm = 20, .left_arm_turn = -90}; /* about the same place */
    CHECK(wave(s) > twisted);
    CHECK(wave(s) < straight);
}

TEST_CASE("a pose's neighbours are the frames beside it, or standing where an action begins and ends")
{
    PoseSet poses = PoseSet::still({.lean = 10});
    const auto lean = [&poses](const char *motion, int frame) {
        const std::vector<double> all = between_neighbours(poses, motion, frame);

        REQUIRE(all.size() == std::size(POSE_VALUES));
        CHECK(all[1] == 0);
        return all[0];
    };

    REQUIRE(POSE_VALUES[0].value == &Pose::lean);
    for (int i = 0; i < WALK_FRAMES; i++) {
        poses.walk[(size_t)i].lean = poses.actions[2][(size_t)i].lean = 100 + i * i;
    }
    CHECK(lean("walk", 3) == (104 + 116) / 2.0);
    CHECK(lean("walk", 0) == (149 + 101) / 2.0);
    CHECK(lean("walk", 7) == (136 + 100) / 2.0);
    CHECK(lean("attack_around", 3) == (104 + 116) / 2.0);
    CHECK(lean("attack_around", 0) == (10 + 101) / 2.0);
    CHECK(lean("attack_around", 7) == (136 + 10) / 2.0);
    CHECK(lean("bow", 4) == 10);
}

TEST_CASE("the poses of a motion are found, each its own, and a joint nobody sees does not jump about")
{
    /* balls for feet and one hand: they tell the pose, and nothing tells where he looks */
    const Figure f = plain_figure({ball(Bone::Torso, Side::Middle, 50, 5), ball(Bone::Shin, Side::Both, 100, 4, 0),
                                   ball(Bone::Hand, Side::Right, 50, 4, 1)});
    const Effort effort = {.rounds = 2, .workers = cores(), .steps = 24};
    Subject right = {f, PoseSet::still({}), {}}, s = right;
    std::vector<double> scores;
    const auto told = [&scores](int, double score) {
        scores.push_back(score);
    };
    const auto apart = [](const Pose &a, const Pose &b, Bone bone, double at) {
        const auto place = [&](const Pose &p) {
            return place_bones({}, p).bone(bone, Side::Right).point(at);
        };
        const Vec3 off = place(a) - place(b);

        return std::sqrt(dot(off, off));
    };
    /* in two facings, which is enough here */
    const auto pictures = [&right](int first) {
        PictureSet all = draw_set(right.figure, right.poses);

        std::erase_if(all, [first](const auto &p) { return p.first < first || p.first >= first + 2 * WALK_FRAMES; });
        return all;
    };

    SUBCASE("a walk")
    {
        for (int i = 0; i < WALK_FRAMES; i++) {
            Pose &p = right.poses.walk[(size_t)i];

            p.right_leg = 25 * std::sin(std::numbers::pi / 4 * i);
            p.left_leg = -p.right_leg;
        }
        const PictureSet original = pictures(64);
        /* how far the feet are apart: how a leg and its knee share it is not seen */
        const auto step = [](const Pose &p) {
            const Skeleton k = place_bones({}, p);

            return k.bone(Bone::Foot, Side::Right).from.x - k.bone(Bone::Foot, Side::Left).from.x;
        };

        fit_motion(s, original, "walk", effort, told);
        for (size_t i = 0; i < WALK_FRAMES; i++) {
            CHECK(std::abs(step(s.poses.walk[i]) - step(right.poses.walk[i])) < 3);
            CHECK(std::abs(s.poses.walk[i].look) < 10);
        }
        CHECK(s.poses.stand == Pose{});
        CHECK(s.poses.actions == PoseSet::still({}).actions);
    }
    SUBCASE("an action, bending with a sword over the head")
    {
        /* what shows how the trunk leans, where the arm goes that the hand is on, and the point of the sword */
        for (const Part &more : {ball(Bone::Torso, Side::Middle, 100, 4), ball(Bone::Hips, Side::Middle, 0, 4),
                                 ball(Bone::Forearm, Side::Right, 0, 3, 1), ball(Bone::Weapon, Side::Right, 100, 3)}) {
            right.figure.parts.push_back(more);
        }
        /* a little back, so that all of it stays in the picture */
        right.poses = s.poses = PoseSet::still({.weapon = 90, .forward = -15});
        s.figure = right.figure;
        for (int i = 0; i < ACTION_FRAMES; i++) {
            Pose &p = right.poses.actions[1][(size_t)i];
            const double far = std::sin(std::numbers::pi * i / 7);

            p.lean = 60 * far;
            p.right_arm = 170 * far;
            p.weapon = 90 - 60 * far;
        }
        const PictureSet original = pictures(192 + 32);
        fit_motion(s, original, ACTION_NAMES[1], effort, told);
        for (size_t i = 0; i < ACTION_FRAMES; i++) {
            CAPTURE(i);
            CHECK(apart(s.poses.actions[1][i], right.poses.actions[1][i], Bone::Torso, 100) < 3);
            CHECK(apart(s.poses.actions[1][i], right.poses.actions[1][i], Bone::Hand, 50) < 3);
            CHECK(apart(s.poses.actions[1][i], right.poses.actions[1][i], Bone::Weapon, 100) < 4);
        }
        CHECK(s.poses.actions[0] == PoseSet::still(s.poses.stand).actions[0]);
        CHECK(s.poses.walk == PoseSet::still(s.poses.stand).walk);
    }
    SUBCASE("a squat, too far from standing to be found from there")
    {
        right.figure.parts = {ball(Bone::Torso, Side::Middle, 100, 6), ball(Bone::Hips, Side::Middle, 0, 6, 1),
                              ball(Bone::Shin, Side::Both, 0, 5), ball(Bone::Shin, Side::Both, 100, 5, 1)};
        s.figure = right.figure;
        for (int i = 0; i < ACTION_FRAMES; i++) {
            Pose &p = right.poses.actions[1][(size_t)i];
            const double far = std::sin(std::numbers::pi * i / 7);

            p.lean = 80 * far;
            p.right_leg = p.left_leg = 90 * far;
            p.right_knee = p.left_knee = 120 * far;
        }
        const PictureSet original = pictures(192 + 32);

        fit_motion(s, original, ACTION_NAMES[1], effort, told);
        for (size_t i = 0; i < ACTION_FRAMES; i++) {
            const Pose &found = s.poses.actions[1][i], &wanted = right.poses.actions[1][i];

            CAPTURE(i);
            CHECK(apart(found, wanted, Bone::Torso, 100) < 4);
            CHECK(apart(found, wanted, Bone::Hips, 0) < 4);
            CHECK(apart(found, wanted, Bone::Shin, 0) < 4);
        }
    }
    REQUIRE(scores.size() == 2);
    CHECK(scores[1] > 0.85);
}

TEST_CASE("fitting the look changes parts and colours, and leaves body and poses alone")
{
    const Subject right = {two_balls(), PoseSet::still({}), {}};
    PictureSet original = draw_set(right.figure, right.poses);
    Subject s = right;
    std::vector<double> scores;

    std::erase_if(original, [](const auto &p) { return p.first != 0 && p.first != 24 && p.first != 195; });
    s.figure.materials[0].colour = {120, 60, 0};
    s.figure.parts[0].shift_front += 2;
    s.figure.body.torso += 1; /* wrong as well, but not its business */
    const Judge judge = judge_look(original);
    const Figure before = s.figure;
    const double at_first = judge(s);

    fit_look(s, judge, {.rounds = 2, .workers = cores(), .steps = 24},
             [&scores](int, double score) { scores.push_back(score); });
    REQUIRE(scores.size() == 2);
    CHECK(scores[1] > at_first + 0.1);
    CHECK(scores[1] == judge(s));
    CHECK(s.figure.body == before.body);
    CHECK(s.poses == right.poses);
    CHECK(s.figure.parts[0] != before.parts[0]);
    CHECK(s.figure.materials[0] != before.materials[0]);
}

TEST_CASE("fitting the figure corrects the body as well, and leaves the poses alone")
{
    const Subject right = {two_balls(), PoseSet::still({}), {}};
    PictureSet original = draw_set(right.figure, right.poses);
    Subject s = right;
    std::vector<double> scores;

    std::erase_if(original, [](const auto &p) { return p.first != 0 && p.first != 24 && p.first != 195; });
    s.figure.materials[0].colour = {120, 60, 0};
    s.figure.body.torso += 4;
    s.poses.stand.lean = 3; /* wrong as well, but others share the poses */
    const Judge judge = judge_look(original);
    const Subject before = s;

    fit_figure(s, judge, {.rounds = 2, .workers = cores(), .steps = 24},
               [&scores](int, double score) { scores.push_back(score); });
    REQUIRE(scores.size() == 2);
    CHECK(scores[1] > judge(before) + 0.1);
    CHECK(scores[1] == judge(s));
    CHECK(s.figure.body != before.figure.body);
    CHECK(s.figure.materials[0] != before.figure.materials[0]);
    CHECK(s.poses == before.poses);
}

TEST_CASE("a joint nobody sees that has strayed in one frame is brought back by the frames beside it")
{
    Subject s = {plain_figure({ball(Bone::Torso, Side::Middle, 100, 5), ball(Bone::Shin, Side::Both, 100, 4)}),
                 PoseSet::still({}),
                 {}};

    for (int i = 0; i < WALK_FRAMES; i++) {
        s.poses.walk[(size_t)i].right_leg = 40 + 20 * (i % 2); /* nobody walks like that: only what is there fits */
    }
    PictureSet original = draw_set(s.figure, s.poses);

    std::erase_if(original, [](const auto &p) { return p.first < 64 || p.first >= 64 + 2 * WALK_FRAMES; });
    s.poses.walk[3].look = 60;
    Subject once = s;

    fit_motion(once, original, "walk", {.rounds = 1, .workers = cores(), .steps = 24}, [](int, double) {});
    CHECK(once.poses.walk[3].look > 40);
    fit_motion(s, original, "walk", {.rounds = 2, .workers = cores(), .steps = 24}, [](int, double) {});
    CHECK(std::abs(s.poses.walk[3].look) < 20);
}

TEST_CASE("fitting the body tells each round and changes only the standing pose")
{
    Subject s = {two_balls(), PoseSet::still({}), {}};
    const PictureSet all = draw_set(s.figure, s.poses);
    const PictureSet original = {{0, all.at(0)}, {24, all.at(24)}};
    std::vector<double> scores;

    s.figure.materials[0].colour = {120, 60, 0};
    s.figure.body.torso += 3;
    const Body wrong = s.figure.body;
    const double before = judge_stand(original)(s);

    fit_body(s, judge_stand(original), {.rounds = 2, .workers = cores(), .steps = 24},
             [&scores](int, double score) { scores.push_back(score); });
    REQUIRE(scores.size() == 2);
    CHECK(scores[0] > before);
    CHECK(scores[1] == judge_stand(original)(s));
    CHECK(s.figure.body != wrong);
    CHECK(s.poses.walk[0] == Pose{});
}
