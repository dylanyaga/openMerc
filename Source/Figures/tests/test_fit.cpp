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
#include <set>

#include "fit/compare.h"
#include "fit/fit.h"
#include "fit/search.h"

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

TEST_CASE("the game's pictures of a character are read by its first number")
{
    const Scratch s;
    const PictureSet set = draw_set(two_balls(), PoseSet::still({}));
    PictureSet back;
    std::string err;

    CHECK_FALSE(load_original(s.dir.string(), 2000, back, err));
    CHECK(err == s.dir.string() + ": there are no pictures of a character that begins at 2000");
    REQUIRE(save_png(set.at(0), s.file("02000.png"), err));
    REQUIRE(save_png(set.at(447), s.file("02447.png"), err));
    REQUIRE(save_png(set.at(8), s.file("02001.png"), err)); /* a number no character draws */
    SDL_Surface *small = SDL_CreateSurface(32, 64, SDL_PIXELFORMAT_RGBA32);

    REQUIRE(small);
    REQUIRE(SDL_SavePNG(small, s.file("02008.png").c_str()));
    SDL_DestroySurface(small);
    REQUIRE_MESSAGE(load_original(s.dir.string(), 2000, back, err), err);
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
    CHECK(err == "there is no motion dance");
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

TEST_CASE("fitting the stand tells each round and changes only the standing pose")
{
    Subject s = {two_balls(), PoseSet::still({}), {}};
    const PictureSet all = draw_set(s.figure, s.poses);
    const PictureSet original = {{0, all.at(0)}, {24, all.at(24)}};
    std::vector<double> scores;

    s.figure.materials[0].colour = {120, 60, 0};
    const double before = judge_stand(original)(s);

    fit_stand(s, original, 2, 4, [&scores](int, double score) { scores.push_back(score); });
    REQUIRE(scores.size() == 2);
    CHECK(scores[0] > before);
    CHECK(scores[1] == judge_stand(original)(s));
    CHECK(s.poses.walk[0] == Pose{});
}
