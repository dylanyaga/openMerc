/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Pictures of small made-up figures, and which picture of a character's set shows what. */
#include "figures_test.h"

#include <SDL3/SDL_surface.h>
#include <set>

#include "Common/char_motion.h"
#include "draw/character_set.h"

namespace {

struct Box {
    int left = PICTURE_SIZE, top = PICTURE_SIZE, right = -1, bottom = -1;
};

Box solid_box(const Picture &p)
{
    Box b;

    for (int y = 0; y < PICTURE_SIZE; y++) {
        for (int x = 0; x < PICTURE_SIZE; x++) {
            if (p.solid(x, y)) {
                b = {std::min(b.left, x), std::min(b.top, y), std::max(b.right, x), std::max(b.bottom, y)};
            }
        }
    }
    return b;
}

constexpr double TO_THE_EYE = 270;

} // namespace

TEST_CASE("a ball is drawn where it is, as large as it is, with clear or solid pixels")
{
    /* seen level, so a place's height is its row */
    const View level = {.elevation = 0, .ground = 60};
    Figure f = plain_figure({ball(Bone::Hips, Side::Middle, 0, 5)});

    f.body.thigh = f.body.shin = 9;
    f.body.ankle = 2; /* the hips are 20 above the ground */
    const Picture p = draw_figure(f, {}, TO_THE_EYE, level);
    const Box b = solid_box(p);

    CHECK(b.left == 27);
    CHECK(b.right == 36);
    CHECK(b.top == 35);
    CHECK(b.bottom == 44);
    for (int i = 0; i < PICTURE_SIZE * PICTURE_SIZE; i++) {
        const uint8_t *at = &p.rgba[(size_t)i * 4];
        const bool clear = at[0] == 0 && at[1] == 0 && at[2] == 0 && at[3] == 0;
        const bool whole = at[3] == 255;

        REQUIRE(clear != whole);
    }
    /* the inner pixels have the material's colour, the rim is darker: it was mixed with black */
    CHECK(p.at(32, 40)[0] == 200);
    CHECK(p.at(32, 40)[1] == 0);
    REQUIRE(p.solid(27, 38));
    CHECK(p.at(27, 38)[0] < 200);
    CHECK(p == draw_figure(f, {}, TO_THE_EYE, level));

    f.parts.clear();
    CHECK(solid_box(draw_figure(f, {}, 0, level)).right == -1);
}

TEST_CASE("the nearer part hides the other one, whichever is drawn first")
{
    Part front = ball(Bone::Hips, Side::Middle, 0, 3, 0), behind = ball(Bone::Hips, Side::Middle, 0, 3, 1);
    const View level = {.elevation = 0, .ground = 60};

    front.shift_front = 6;
    behind.shift_front = -6;
    for (const auto &parts : {std::vector{front, behind}, std::vector{behind, front}}) {
        const Figure f = plain_figure(parts);
        const Picture to_us = draw_figure(f, {}, TO_THE_EYE, level), from_us = draw_figure(f, {}, 90, level);
        const int y = (solid_box(to_us).top + solid_box(to_us).bottom) / 2;

        CHECK(to_us.at(32, y)[0] == 200);
        CHECK(from_us.at(32, y)[1] == 200);
    }
}

TEST_CASE("what lies outside of the picture is left out")
{
    const Figure f = plain_figure({ball(Bone::Head, Side::Middle, 100, 45)});
    const Box b = solid_box(draw_figure(f, {}, 0));

    CHECK(b.left == 0);
    CHECK(b.top == 0);
    CHECK(b.right == PICTURE_SIZE - 1);
}

TEST_CASE("a picture knows how many pixels of its figure it has lost")
{
    const auto solid = [](const Picture &p) {
        int n = 0;

        for (int i = 0; i < PICTURE_SIZE * PICTURE_SIZE; i++) {
            n += p.solid(i % PICTURE_SIZE, i / PICTURE_SIZE);
        }
        return n;
    };
    const Figure small = plain_figure({ball(Bone::Hips, Side::Middle, 50, 6)});
    const Picture whole = draw_figure(small, {}, 0);
    const Box box = solid_box(whole);

    CHECK(whole.lost == 0);
    REQUIRE(box.top > 0);
    for (const int up : {box.top, box.top + 1, box.top + 5, box.top + 8, box.bottom - PICTURE_SIZE + 1,
                         box.bottom - PICTURE_SIZE - 3}) { /* over the upper edge, and over the lower one */
        View view;

        view.ground -= up;
        const Picture p = draw_figure(small, {}, 0, view);

        CHECK(solid(p) + p.lost == solid(whole));
        CHECK((p.lost > 0) == (up > box.top || up < box.bottom - PICTURE_SIZE + 1)); /* at the edge is not over it */
    }
    /* over three edges at once */
    const Picture large = draw_figure(plain_figure({ball(Bone::Head, Side::Middle, 100, 38)}), {}, 0);

    const Picture half = draw_figure(plain_figure({ball(Bone::Hips, Side::Middle, 50, 19)}), {}, 0);

    REQUIRE(half.lost == 0);
    CHECK(solid(large) + large.lost == doctest::Approx(4 * solid(half)).epsilon(0.03));
    CHECK(large.lost > 1000);
}

TEST_CASE("the light: a surface that faces it is brighter, a shine is narrow")
{
    const View level = {.elevation = 0, .ground = 60, .light = {0, 0, 1}};
    Part tube;

    tube.bone = Bone::Hips;
    tube.rings = {{0, 12, 12, 12}, {100, 12, 12, 12}};
    Figure f = plain_figure({tube});
    const auto middle_and_side = [&] {
        const Picture p = draw_figure(f, {}, TO_THE_EYE, level);
        const Box b = solid_box(p);
        const int y = (b.top + b.bottom) / 2;

        return std::pair{(int)p.at(32, y)[0], (int)p.at(32 + 7, y)[0]};
    };

    f.materials[0] = {"dull", {200, 0, 0}, 0, 100, 0, 1};
    const auto [dull_middle, dull_side] = middle_and_side();

    f.materials[0] = {"shiny", {200, 0, 0}, 0, 0, 100, 20};
    const auto [shiny_middle, shiny_side] = middle_and_side();

    CHECK(dull_middle > 190);
    CHECK(dull_side < dull_middle);
    CHECK(shiny_middle > 190);
    CHECK(shiny_side < dull_side / 2);
}

TEST_CASE("a grain speckles a surface, and the speckles stay with the part")
{
    const View level = {.elevation = 0, .ground = 60, .light = {0, 0, 1}};
    Part tube;

    tube.bone = Bone::Hips;
    tube.rings = {{0, 12, 12, 12}, {100, 12, 12, 12}};
    Figure f = plain_figure({tube});

    f.materials[0] = {"steel", {120, 120, 120}, 100, 0, 0, 1};
    const Picture smooth = draw_figure(f, {}, TO_THE_EYE, level);

    f.materials[0].grain = 40;
    const Picture rough = draw_figure(f, {}, TO_THE_EYE, level);
    const Box b = solid_box(rough);
    const int y = (b.top + b.bottom) / 2;
    int lighter = 0, darker = 0;

    for (int x = 25; x < 40; x++) {
        CHECK(smooth.at(x, y)[0] == 120);
        lighter += rough.at(x, y)[0] > 120;
        darker += rough.at(x, y)[0] < 120;
        CHECK(rough.at(x, y)[0] >= 120 * 6 / 10);
        CHECK(rough.at(x, y)[0] <= 120 * 14 / 10);
    }
    CHECK(lighter > 2);
    CHECK(darker > 2);
    CHECK(solid_box(smooth).left == b.left);
    CHECK(solid_box(smooth).top == b.top);

    Pose higher;

    higher.rise = 1;
    const Picture moved = draw_figure(f, higher, TO_THE_EYE, level);

    for (int x = 25; x < 40; x++) {
        CHECK(moved.at(x, y - 1)[0] == rough.at(x, y)[0]);
    }
}

TEST_CASE("each pattern marks a surface its own way and leaves its outline alone")
{
    const View level = {.elevation = 0, .ground = 60, .light = {0, 0, 1}};
    Part tube;

    tube.bone = Bone::Hips;
    tube.rings = {{0, 12, 12, 12}, {100, 12, 12, 12}};
    Figure f = plain_figure({tube});

    f.materials[0] = {"skin", {120, 120, 120}, 100, 0, 0, 1};
    const Picture plain = draw_figure(f, {}, TO_THE_EYE, level);
    std::vector<Picture> seen = {plain};

    for (const Pattern p : {Pattern::Stripes, Pattern::Spots, Pattern::Scales}) {
        f.materials[0].pattern = p;
        f.materials[0].marked = 50;
        const Picture marked = draw_figure(f, {}, TO_THE_EYE, level);
        const Box a = solid_box(plain), b = solid_box(marked);

        CHECK(a.left == b.left);
        CHECK(a.top == b.top);
        CHECK(a.right == b.right);
        CHECK(a.bottom == b.bottom);
        for (const Picture &other : seen) {
            CHECK_FALSE(marked == other);
        }
        seen.push_back(marked);
    }
}

TEST_CASE("a set has the pictures the game asks for")
{
    PoseSet s = PoseSet::still({});
    std::set<int> offsets;

    s.stand.lean = 1;
    for (int i = 0; i < WALK_FRAMES; i++) {
        s.walk[(size_t)i].lean = 10 + i;
        for (int a = 0; a < ACTIONS; a++) {
            s.actions[(size_t)a][(size_t)i].lean = 100 + 10 * a + i;
        }
    }
    const std::vector<SetPicture> all = set_pictures(s);
    const auto lean = [&all](int offset) {
        return std::ranges::find(all, offset, &SetPicture::offset)->pose.lean;
    };

    for (const SetPicture &p : all) {
        offsets.insert(p.offset);
    }
    std::set<int> wanted;

    for (int i = 0; i < 448; i++) {
        if (i >= 64 || i % 8 == 0) {
            wanted.insert(i);
        }
    }
    CHECK(wanted.size() == 392);
    CHECK(all.size() == 392);
    CHECK(offsets == wanted);
    CHECK(lean(56) == 1);
    CHECK(lean(64) == 10);
    CHECK(lean(127) == 17);
    CHECK(lean(130) == 1);
    CHECK(lean(192) == 100);      /* the first action, its first facing */
    CHECK(lean(192 + 8) == 100);  /* the next facing */
    CHECK(lean(192 + 35) == 113); /* the second action */
    CHECK(lean(447) == 177);
}

TEST_CASE("he looks where the game moves him")
{
    const std::vector<SetPicture> all = set_pictures(PoseSet::still({}));

    for (const CharMotion &m : CHAR_MOTIONS) {
        if (m.kind != CharMotion::Kind::Walk) {
            continue;
        }
        /* as the client moves a walking character over the screen (tile_animation.cpp); down is positive there */
        const Vec3 way = unit({16.0 * (m.dx + m.dy), -8.0 * (m.dx - m.dy), 0});
        const double yaw = std::ranges::find(all, m.picture, &SetPicture::offset)->yaw;
        /* as steep as the tiles are drawn: they are twice as wide as high */
        Vec3 looks = Eye({.elevation = 30}, yaw).direction({1, 0, 0});

        looks.z = 0; /* flat on the screen */
        CHECK(length(unit(looks) - way) < 1e-6);
    }
}

TEST_CASE("a turn goes the short way from one facing to the next")
{
    PoseSet s = PoseSet::still({});

    s.turn = {0, 10, 20, 40};
    const std::vector<SetPicture> all = set_pictures(s);

    for (const CharMotion &m : CHAR_MOTIONS) {
        if (m.kind != CharMotion::Kind::Turn) {
            continue;
        }
        const auto yaw = [&](int i) {
            return std::ranges::find(all, m.picture + i, &SetPicture::offset)->yaw;
        };
        const auto apart = [](double a, double b) {
            return std::abs(std::remainder(a - b, 360));
        };

        CHECK(apart(yaw(0), facing_yaw(m.from)) < 1e-9);
        CHECK(apart(yaw(3), facing_yaw(m.from)) == doctest::Approx(40));
        CHECK(apart(yaw(3), facing_yaw(m.to)) == doctest::Approx(5));
    }
}

TEST_CASE("each picture of a set is the figure in its own pose, from its own side, as this eye sees it")
{
    const Figure f = plain_figure({ball(Bone::Head, Side::Middle, 50, 4), ball(Bone::Hand, Side::Both, 100, 3, 1)});
    const View near = {.elevation = 40, .ground = 50};
    PoseSet s = PoseSet::still({});
    double angle = 0;

    /* no two alike, but for the turns: they have the standing one */
    s.stand.right_arm = angle;
    for (Pose &p : s.walk) {
        p.right_arm = angle += 2;
    }
    for (auto &action : s.actions) {
        for (Pose &p : action) {
            p.right_arm = angle += 2;
        }
    }
    const PictureSet drawn = draw_set(f, s, near);
    int wrong = 0;

    REQUIRE(drawn.size() == 392);
    for (const SetPicture &p : set_pictures(s)) {
        wrong += !(drawn.at(p.offset) == draw_figure(f, p.pose, p.yaw, near));
    }
    CHECK(wrong == 0);
    CHECK_FALSE(drawn.at(64) == drawn.at(65));
    CHECK_FALSE(drawn.at(0) == draw_figure(f, s.stand, facing_yaw(DX_UP)));
}

TEST_CASE("a set is saved by offset and never over pictures that are there, unless asked to")
{
    const Scratch s;
    const Figure f = plain_figure({ball(Bone::Torso, Side::Middle, 50, 6)});
    std::map<int, Picture> set = draw_set(f, PoseSet::still({}));
    const std::string folder = s.file("new");
    std::string err;

    REQUIRE(set.size() == 392);
    REQUIRE_MESSAGE(save_set(set, folder, false, err), err);
    SDL_Surface *p = SDL_LoadPNG((folder + "/064.png").c_str());

    REQUIRE(p);
    SDL_Surface *rgba = SDL_ConvertSurface(p, SDL_PIXELFORMAT_RGBA32);

    REQUIRE(rgba);
    CHECK(rgba->w == PICTURE_SIZE);
    REQUIRE(rgba->h == PICTURE_SIZE);
    Picture back;

    for (int y = 0; y < PICTURE_SIZE; y++) {
        const uint8_t *row = (const uint8_t *)rgba->pixels + y * rgba->pitch;

        std::copy(row, row + PICTURE_SIZE * 4, &back.rgba[(size_t)(y * PICTURE_SIZE) * 4]);
    }
    CHECK(back == set[64]);
    SDL_DestroySurface(rgba);
    SDL_DestroySurface(p);

    std::filesystem::remove(folder + "/000.png");
    CHECK_FALSE(save_set(set, folder, false, err));
    CHECK(err == (std::filesystem::path(folder) / "008.png").string() + ": already exists");
    CHECK_FALSE(std::filesystem::exists(folder + "/000.png")); /* nothing was written */
    CHECK(save_set(set, folder, true, err));
    CHECK(std::filesystem::exists(folder + "/000.png"));
}
