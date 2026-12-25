/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/*
 * What the GPU renderer draws, without a GPU: the list of quads
 * (gfx/quad_batch.h), where the tiles lie on the canvas (game/iso.h), where
 * shadows can lie (gfx/shadow_pictures.h) and the pictures of the spells
 * (gfx/spell_pictures.h).
 */
#include "doctest.h"
#include "interface_doubles.h"

#include "Common/spell_visuals.h"
#include <algorithm>
#include <cmath>

#include "game/iso.h"
#include "gfx/fx_bits.h"
#include "gfx/noise.h"
#include "gfx/quad_batch.h"
#include "gfx/shadow_pictures.h"
#include "gfx/spell_pictures.h"

namespace {

/* textures are only names here */
Texture texture(size_t n, int layer)
{
    return {reinterpret_cast<SDL_GPUTexture *>(n), layer, 64, 64};
}
const Texture ONE = texture(1, 0), NEXT_LAYER = texture(1, 5), BODY = texture(2, 3);

struct Box {
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
};
Box box_of(const std::vector<QuadBatch::Vertex> &v)
{
    Box b;

    for (const auto &p : v) {
        b.left = std::min(b.left, p.x);
        b.right = std::max(b.right, p.x);
        b.top = std::min(b.top, p.y);
        b.bottom = std::max(b.bottom, p.y);
    }
    return b;
}

/* a spell's picture in one pass, on a character whose tile has its foot at 100, 200 */
QuadBatch picture(int kind, float seconds, bool front)
{
    QuadBatch q;
    SpellPictures s(q);

    s.draw(kind, (int)(seconds * 18 * 16), front, {100, 200}, BODY);
    return q;
}

/* the vertices with that picture (PLAIN_COLOUR: with none) */
int vertices_of(const QuadBatch &q, const Texture &t)
{
    return (int)std::count_if(q.vertices().begin(), q.vertices().end(),
                              [&](const QuadBatch::Vertex &v) { return v.layer == t.layer; });
}

} // namespace

/* ---- the tiles on the canvas ---- */

TEST_CASE("iso: a tile east is right and down, a tile north right and up, and the player's own stays in the middle")
{
    modern(1920, 1080);
    const Layout &l = client().layout;
    const ui_point me = iso_foot(l, TILEX / 2, TILEY / 2, WORLD_XOFF, 0);
    const ui_point east = iso_foot(l, TILEX / 2 + 1, TILEY / 2, WORLD_XOFF, 0);
    const ui_point north = iso_foot(l, TILEX / 2, TILEY / 2 + 1, WORLD_XOFF, 0);

    CHECK(east.x - me.x == 16);
    CHECK(east.y - me.y == 8);
    CHECK(north.x - me.x == 16);
    CHECK(north.y - me.y == -8);
    CHECK(std::abs(me.x - 1920 / 2) <= 16);
    CHECK(std::abs(me.y - 8 - (1080 / 2)) <= 8);
    const ui_point moved = iso_foot(l, TILEX / 2, TILEY / 2, WORLD_XOFF - 5, 3);
    CHECK(moved.x == me.x - 5);
    CHECK(moved.y == me.y + 3);
}

TEST_CASE("iso: the point in the middle of a drawn tile is found on that tile again")
{
    for (int w : {1024, 1366, 1920, 1921}) {
        modern(w, 1080);
        const Layout &l = client().layout;

        for (int y = 0; y < TILEY; y += 5) {
            for (int x = 0; x < TILEX; x += 3) {
                const ui_point foot = iso_foot(l, x, y, WORLD_XOFF, 0);
                const ui_point at = iso_tile32(l, foot.x, foot.y - 8); /* the diamond reaches 16 up from its foot */

                CHECK(at.x / 32 == x);
                CHECK(at.y / 32 == y);
            }
        }
    }
}

/* ---- the quads ---- */

TEST_CASE("quads: one is two triangles over its box, with its texture's part, tint and effect")
{
    QuadBatch q;

    q.fx = 77;
    q.quad(ONE, 10, 20, 30, 40, 0.25f, 0.5f, 0.75f, 1.0f, 0x112233, 200);
    REQUIRE(q.vertices().size() == 4);
    const Box b = box_of(q.vertices());
    CHECK(b.left == 10);
    CHECK(b.right == 40);
    CHECK(b.top == 20);
    CHECK(b.bottom == 60);
    float covered = 0; /* its triangles, all the same way round */
    for (int n = 0; n < 6; n += 3) {
        const auto &a = q.vertices()[(size_t)QuadBatch::TRIANGLES[n]];
        const auto &c = q.vertices()[(size_t)QuadBatch::TRIANGLES[n + 1]];
        const auto &d = q.vertices()[(size_t)QuadBatch::TRIANGLES[n + 2]];
        const float twice = (c.x - a.x) * (d.y - a.y) - (c.y - a.y) * (d.x - a.x);

        CHECK(twice > 0);
        covered += twice / 2;
    }
    CHECK(covered == 30 * 40);
    for (const auto &v : q.vertices()) {
        CHECK(v.u == (v.x == 10 ? 0.25f : 0.75f));
        CHECK(v.v == (v.y == 20 ? 0.5f : 1.0f));
        CHECK(v.r == 0x11);
        CHECK(v.g == 0x22);
        CHECK(v.b == 0x33);
        CHECK(v.a == 200);
        CHECK(v.fx == 77);
    }
}

TEST_CASE("quads: neighbours with the same texture and blending share a batch, in drawing order")
{
    QuadBatch q;
    auto add = [&](const Texture &t, Blend b) {
        q.blend = b;
        q.quad(t, 0, 0, 1, 1, 0, 0, 1, 1, 0xFFFFFF, 255);
    };

    add(ONE, Blend::Normal);
    add(ONE, Blend::Normal);
    add(BODY, Blend::Normal);
    add(BODY, Blend::Add);
    add(ONE, Blend::Normal);
    REQUIRE(q.batches().size() == 4);
    CHECK(q.batches()[0].count == 2);
    CHECK(q.batches()[1].texture == BODY.gpu);
    CHECK(q.batches()[1].first == 2);
    CHECK(q.batches()[2].blend == Blend::Add);
    CHECK(q.batches()[3].first == 4);
    q.clear();
    CHECK(q.vertices().empty());
    CHECK(q.batches().empty());

    add(ONE, Blend::Normal);
    q.program = Program::Spells; /* another shader: a batch of its own too */
    add(ONE, Blend::Normal);
    REQUIRE(q.batches().size() == 2);
    CHECK(q.batches()[1].program == Program::Spells);
}

TEST_CASE("quads: pictures of one size and plain colours are drawn together")
{
    QuadBatch q;
    auto add = [&](const Texture &t) {
        q.quad(t, 0, 0, 1, 1, 0, 0, 1, 1, 0xFFFFFF, 255);
    };

    add(PLAIN_COLOUR); /* it needs no texture, so the next one's will do */
    add(ONE);
    add(NEXT_LAYER);
    add(PLAIN_COLOUR);
    REQUIRE(q.batches().size() == 1);
    CHECK(q.batches()[0].texture == ONE.gpu);
    CHECK(q.batches()[0].count == 4);
    CHECK(q.vertices()[0].layer == -1);
    CHECK(q.vertices()[4].layer == 0);
    CHECK(q.vertices()[8].layer == 5);
    CHECK(q.vertices()[12].layer == -1);
    add(BODY);
    REQUIRE(q.batches().size() == 2);
    CHECK(q.batches()[1].texture == BODY.gpu);
    CHECK(q.vertices()[16].layer == 3);
}

TEST_CASE("quads: what does not touch the canvas is left out, zoomed or not")
{
    QuadBatch q;
    auto kept = [&](float x, float y) {
        q.clear();
        q.quad(ONE, x, y, 10, 20, 0, 0, 1, 1, 0xFFFFFF, 255);
        return !q.vertices().empty();
    };

    q.canvas_w = 100, q.canvas_h = 80;
    CHECK(kept(0, 0));
    CHECK(kept(-9, -19));
    CHECK(kept(99, 79));
    CHECK_FALSE(kept(-10, 0));
    CHECK_FALSE(kept(0, -20));
    CHECK_FALSE(kept(100, 0));
    CHECK_FALSE(kept(0, 80));
    q.zoom = 2.0f, q.zoom_x = 50, q.zoom_y = 40; /* the canvas shows 25..75, 20..60 of the world */
    CHECK_FALSE(kept(75, 30));
    CHECK(kept(74, 30));
    CHECK_FALSE(kept(15, 30));
    CHECK(kept(16, 30));
}

TEST_CASE("quads: they carry where their thing stands, and a cut begins a new batch")
{
    QuadBatch q;
    auto add = [&]() {
        q.quad(ONE, 0, 0, 1, 1, 0, 0, 1, 1, 0xFFFFFF, 255);
    };

    add();
    q.zoom = 2.0f; /* the place is told before the zoom */
    q.stand_x = 7, q.stand_y = 9;
    add();
    CHECK(q.vertices()[0].stand_x == QuadBatch::NOWHERE);
    CHECK(q.vertices()[4].stand_x == 7);
    CHECK(q.vertices()[7].stand_y == 9);
    CHECK(q.batches().size() == 1);

    CHECK(q.cut() == 1);
    CHECK(q.batches().size() == 1);
    add();
    add();
    REQUIRE(q.batches().size() == 2); /* the same texture, but cut */
    CHECK(q.batches()[1].first == 2);
    CHECK(q.batches()[1].count == 2);

    q.cut();
    q.clear(); /* a cut nothing came after goes with the frame */
    add();
    add();
    CHECK(q.batches().size() == 1);
}

TEST_CASE("quads: a zoom keeps its centre where it is and moves the rest away from it")
{
    QuadBatch q;

    q.zoom = 2.0f;
    q.zoom_x = 100;
    q.zoom_y = 50;
    q.quad(ONE, 100, 50, 10, 10, 0, 0, 1, 1, 0xFFFFFF, 255);
    q.quad(ONE, 90, 40, 10, 10, 0, 0, 1, 1, 0xFFFFFF, 255);
    const Box b = box_of(q.vertices());
    CHECK(b.left == 80);
    CHECK(b.top == 30);
    CHECK(b.right == 120);
    CHECK(b.bottom == 70);
}

TEST_CASE("quads: a turned one points along its angle, zoomed too")
{
    QuadBatch q;

    q.turned(ONE, 100, 50, 2, 40, 1.0f, 0.0f, 0xFFFFFF, 255); /* its up is to the right */
    Box b = box_of(q.vertices());
    CHECK(b.left == 80);
    CHECK(b.right == 120);
    CHECK(b.top == 49);
    CHECK(b.bottom == 51);
    q.clear();
    q.zoom = 0.5f;
    q.turned(ONE, 0, 0, 2, 40, 0.0f, 1.0f, 0xFFFFFF, 255);
    b = box_of(q.vertices());
    CHECK(b.bottom - b.top == 20);
    CHECK(b.right - b.left == 1);
}

TEST_CASE("quads: more than fit are left out, never written past the buffer")
{
    QuadBatch q;

    for (size_t n = 0; n < QuadBatch::MOST + 10; n++) {
        q.quad(ONE, 0, 0, 1, 1, 0, 0, 1, 1, 0xFFFFFF, 255);
    }
    CHECK(q.vertices().size() == QuadBatch::MOST * 4);
    CHECK((size_t)q.batches().back().count == QuadBatch::MOST);
}

/* ---- the spells ---- */

TEST_CASE("falling: every cell whose drop can be seen is asked, and hardly any other")
{
    constexpr int W = 1920, H = 1080;
    struct Kind {
        unsigned int nr;
        int w, h, reach, layers;
    };
    static constexpr Kind kinds[] = {{WEATHER_RAIN, RAIN_CELL_W, RAIN_CELL_H, RAIN_REACH, RAIN_LAYERS},
                                     {WEATHER_RAIN_RINGS, RAIN_CELL_W, RAIN_CELL_H, RAIN_REACH, RAIN_LAYERS},
                                     {WEATHER_SNOW, SNOW_CELL_W, SNOW_CELL_H, SNOW_REACH, SNOW_LAYERS},
                                     {WEATHER_EMBERS, EMBER_CELL_W, EMBER_CELL_H, EMBER_REACH, EMBER_LAYERS},
                                     {WEATHER_GLINTS, GLINT_CELL_W, GLINT_CELL_H, GLINT_REACH, GLINT_LAYERS}};

    modern(W, H);
    const ui_point first = iso_foot(client().layout, 0, 0, WORLD_XOFF, 0);
    for (float zoom : {0.5f, 1.0f, 3.0f}) {
        const WorldView view = {zoom, W / 2, H / 2, 500, 300};
        const float gx = (float)(16 * (view.map_x + view.map_y) + 16 - first.x),
                    gy = (float)(8 * (view.map_x - view.map_y) + 8 - first.y);

        for (const Kind &k : kinds) {
            const FallingCells c = falling_cells(k.nr, view, gx, gy, W, H);
            int missing = 0;

            CAPTURE(zoom);
            CAPTURE(k.nr);
            CHECK(c.kind == k.nr);
            CHECK(c.layers == k.layers);
            for (int y = 0; y <= H; y += 40) {
                for (int x = 0; x <= W; x += 40) { /* a drop seen here is over a point of the ground further down */
                    const float px = view.zoom_x + (float)(x - view.zoom_x) / zoom + gx,
                                py = view.zoom_y + (float)(y - view.zoom_y) / zoom + gy;

                    for (int up : {0, k.reach / 2, k.reach}) {
                        const float gy2 = py + (float)up; /* the tile there, if the window has it */
                        const float tx = (px / 16.0f + gy2 / 8.0f) / 2.0f - (float)view.map_x,
                                    ty = (px / 16.0f - gy2 / 8.0f) / 2.0f - (float)view.map_y;

                        if (tx < 0 || ty < 0 || tx >= TILEX || ty >= TILEY) {
                            continue;
                        }
                        const int cx = (int)std::floor(px / (float)k.w), cy = (int)std::floor(gy2 / (float)k.h);

                        missing += cx < c.first_x || cy < c.first_y || cx >= c.first_x + c.count_x ||
                                   cy >= c.first_y + c.count_y;
                    }
                }
            }
            CHECK(missing == 0);
            /* never more than the window's tiles have, and only a part of them when the world is close */
            const int all = (16 * (TILEX + TILEY) / k.w + 2) * (8 * (TILEX + TILEY) / k.h + 2);

            CHECK(c.count_x * c.count_y <= (zoom > 1.0f ? all / 2 : all));
            CHECK(c.vertices() == c.count_x * c.count_y * k.layers * 6);
        }
    }
    /* the window's tiles are nowhere on the canvas: nothing to draw */
    const FallingCells none = falling_cells(WEATHER_RAIN, {1.0f, 0, 0, 500, 300}, 0, 0, W, H);
    CHECK(none.vertices() == 0);
    QuadBatch q;
    q.falling(ONE, none);
    CHECK(q.batches().empty());
    q.falling(ONE, falling_cells(WEATHER_RAIN, {1.0f, 0, 0, 0, 0}, 0, 0, W, H));
    q.quad(ONE, 0, 0, 1, 1, 0, 0, 1, 1, 0xFFFFFF, 255);
    REQUIRE(q.batches().size() == 2);
    CHECK(q.batches()[0].program == Program::Falling);
    CHECK(q.batches()[0].count == q.batches()[0].cells.vertices());
    CHECK(q.batches()[1].first == 0);
}

TEST_CASE("noise: it runs smoothly, over its edges too, about as much light as dark")
{
    constexpr int N = NOISE_UNITS * NOISE_STEPS;
    const std::vector<unsigned char> p = noise_picture();
    double sum = 0;
    int steepest = 0, least = 255, most = 0;

    REQUIRE(p.size() == (size_t)N * N);
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            const int here = p[(size_t)y * N + (size_t)x], right = p[(size_t)y * N + (size_t)((x + 1) % N)],
                      below = p[(size_t)((y + 1) % N) * N + (size_t)x];

            sum += here;
            steepest = std::max({steepest, std::abs(here - right), std::abs(here - below)});
            least = std::min(least, here);
            most = std::max(most, here);
        }
    }
    CHECK(sum / (N * N) == doctest::Approx(127.5).epsilon(0.03));
    CHECK(steepest <= 32); /* (a whole unit is 16 pixels) */
    CHECK(least < 20);
    CHECK(most > 235);
}

TEST_CASE("spell pictures: every kind draws something, near its character, and is over after two seconds")
{
    for (int kind = SPELL_VISUAL_NONE + 1; kind <= SPELL_VISUAL_SKUA_SUMMON; kind++) {
        if (kind == SPELL_VISUAL_BLAST_KILL || kind == SPELL_VISUAL_TELEPORT_LEAVE ||
            kind == SPELL_VISUAL_UNDEAD_KILL) { /* they start another kind's picture (server_packets.cpp) */
            continue;
        }
        INFO("kind ", kind);
        size_t drawn = 0;

        for (float t = 0.1f; t < 2.0f; t += 0.1f) {
            for (bool front : {false, true}) {
                const QuadBatch q = picture(kind, t, front);
                const Box b = box_of(q.vertices());

                drawn += q.vertices().size();
                if (!q.vertices().empty()) {
                    CHECK(b.left > 100 - 90);
                    CHECK(b.right < 100 + 90);
                    CHECK(b.top > 200 - 170);
                    CHECK(b.bottom < 200 + 45);
                }
            }
        }
        CHECK(drawn > 0);
        for (bool front : {false, true}) {
            int seen = 0;
            const QuadBatch q = picture(kind, 2.05f, front);

            for (const auto &v : q.vertices()) {
                seen += v.a > 0;
            }
            CHECK(seen == 0);
        }
    }
}

TEST_CASE("spell pictures: a number that is no kind draws nothing")
{
    for (int kind : {0, (int)SPELL_VISUAL_SKUA_SUMMON + 1, 100, (int)SPELL_VISUAL_BLAST_KILL}) {
        CHECK(picture(kind, 0.8f, false).vertices().empty());
        CHECK(picture(kind | SPELL_VISUAL_CASTER, 0.8f, true).vertices().empty());
    }
}

TEST_CASE("spell pictures: a good spell's circle lies at the feet behind him, a harmful one's hangs over his head in "
          "front")
{
    /* the circle's lines are the one thing drawn with 2.2 wide under-lines: many more quads in the pass it is in */
    const auto middle = [](const QuadBatch &q) {
        double sum = 0, n = 0;
        for (const auto &v : q.vertices()) {
            if (!v.fx) {
                sum += v.y;
                n++;
            }
        }
        return sum / n;
    };
    const QuadBatch bless_back = picture(SPELL_VISUAL_BLESS, 0.8f, false),
                    bless_front = picture(SPELL_VISUAL_BLESS, 0.8f, true);
    const QuadBatch stun_back = picture(SPELL_VISUAL_STUN, 0.8f, false),
                    stun_front = picture(SPELL_VISUAL_STUN, 0.8f, true);

    CHECK(vertices_of(bless_back, PLAIN_COLOUR) > vertices_of(bless_front, PLAIN_COLOUR) + 500);
    CHECK(vertices_of(stun_front, PLAIN_COLOUR) > vertices_of(stun_back, PLAIN_COLOUR) + 500);
    CHECK(middle(bless_back) > 180); /* the foot is at 200 */
    CHECK(middle(stun_front) < 160);
}

TEST_CASE("spell pictures: the lasting protections put an edge round the character, behind him, but not round their "
          "caster")
{
    for (int kind : {SPELL_VISUAL_PROTECT, SPELL_VISUAL_ENHANCE, SPELL_VISUAL_BLESS, SPELL_VISUAL_MSHIELD,
                     SPELL_VISUAL_LIGHT, SPELL_VISUAL_GUARDIAN}) {
        CHECK(vertices_of(picture(kind, 0.8f, false), BODY) > 0);
        CHECK(vertices_of(picture(kind, 0.8f, true), BODY) == 0);
        CHECK(vertices_of(picture(kind | SPELL_VISUAL_CASTER, 0.8f, false), BODY) == 0);
    }
    CHECK(vertices_of(picture(SPELL_VISUAL_CURSE, 0.8f, false), BODY) == 0);
    CHECK(vertices_of(picture(SPELL_VISUAL_HEAL, 0.8f, false), BODY) == 0);
}

TEST_CASE("spell pictures: they leave the quads after them unchanged")
{
    for (int kind = SPELL_VISUAL_NONE + 1; kind <= SPELL_VISUAL_SKUA_SUMMON; kind++) {
        for (bool front : {false, true}) {
            const QuadBatch q = picture(kind, 0.9f, front);

            CHECK(q.fx == 0);
            CHECK(q.blend == Blend::Normal);
        }
    }
}

namespace {

/* shadows of a thing two tiles high and one wide (39 pixels, 22), the window's tile 0, 0 has its foot at 300, 500 */
struct Shadows {
    static constexpr Foot ORIGIN = {300, 500};
    QuadBatch ground, frame;
    ShadowPictures pictures{ground, frame};
    Texture thing = BODY;

    Shadows()
    {
        thing.shape = {21, 17, 42, 63, 64};
    }
    static Foot foot_of(int x, int y)
    {
        return {ORIGIN.x + 16 * (x + y), ORIGIN.y + 8 * (x - y)};
    }
    /* what is dark at most, in the window's tiles */
    static Box tiles(const QuadBatch &q, size_t from = 0, size_t count = 4)
    {
        std::vector<QuadBatch::Vertex> v(q.vertices().begin() + (std::ptrdiff_t)from,
                                         q.vertices().begin() + (std::ptrdiff_t)(from + count));
        for (auto &p : v) {
            const float sum = (p.x - (float)ORIGIN.x) / 16 + 1, difference = (p.y - (float)ORIGIN.y + 8) / 8;

            p.x = (sum + difference) / 2;
            p.y = (sum - difference) / 2;
        }
        return box_of(v);
    }
};

} // namespace

TEST_CASE("shadow pictures: a thing's lies on the ground from its foot away from the light, as long as it is high")
{
    Shadows s;
    const float lamp[4] = {16.5f, 20.5f, 6}, sun[4] = {0, -1, 1};

    s.pictures.on_ground(s.thing, {5000, 0, 0, 0}, Shadows::foot_of(20, 20), Shadows::ORIGIN, 3, lamp);
    REQUIRE(s.ground.vertices().size() == 4);
    CHECK(s.frame.vertices().empty());
    CHECK(s.ground.batches()[0].program == Program::Shadows);
    CHECK(s.ground.batches()[0].blend == Blend::Darker);
    for (const auto &v : s.ground.vertices()) {
        CHECK(v.fx == 3);
        CHECK(v.stand_x == 20.5f);
        CHECK(v.stand_y == 20.5f);
        CHECK(v.u == 32);
        CHECK(v.v == 56);
    }
    /* the light is 4 tiles away and 4 over its head: its shadow is 2 tiles long, and hardly more is asked */
    const Box lit = Shadows::tiles(s.ground);
    CHECK(lit.left == doctest::Approx(20.5));
    CHECK(lit.right > 22.5f);
    CHECK(lit.right < 23.2f);
    CHECK(lit.bottom - 20.5f == doctest::Approx(20.5f - lit.top));
    CHECK(lit.bottom - 20.5f > 0.5f); /* it gets wider */
    CHECK(lit.bottom - 20.5f < 1.2f);

    /* the sun stands towards -y, as steep as the thing is high */
    s.ground.clear();
    s.pictures.on_ground(s.thing, {5000, 0, 0, 0}, Shadows::foot_of(20, 20), Shadows::ORIGIN, 0, sun);
    const Box day = Shadows::tiles(s.ground);
    CHECK(day.top == doctest::Approx(20.5));
    CHECK(day.bottom > 22.5f);
    CHECK(day.bottom < 23.2f);
    CHECK(day.right - day.left < 1.6f);

    /* a light no higher than the thing: as far as shadows go, and it starts where the thing touches the ground */
    const float low[4] = {16.5f, 20.5f, 1.5f};
    s.ground.clear();
    s.pictures.on_ground(s.thing, {5000, 0, 16, 8}, Shadows::foot_of(20, 20), Shadows::ORIGIN, 1, low);
    const Box long_one = Shadows::tiles(s.ground);
    CHECK(long_one.left == doctest::Approx(21.5));
    CHECK(long_one.right == doctest::Approx(21.5 + SHADOW_REACH));
}

TEST_CASE("shadow pictures: a fence has one for each line it is made of, as wide as the line")
{
    const float sun[4] = {0, -1, 1};
    Shadows s;

    s.pictures.on_ground(s.thing, {1172, FENCE_NORTH | FENCE_SOUTH, 0, 0}, Shadows::foot_of(20, 20), Shadows::ORIGIN, 0,
                         sun);
    REQUIRE(s.ground.vertices().size() == 4);
    CHECK(s.ground.vertices()[0].r == (FENCE_NORTH | FENCE_SOUTH));
    const Box straight = Shadows::tiles(s.ground);
    CHECK(straight.left == doctest::Approx(20.5 - 0.9));
    CHECK(straight.right == doctest::Approx(20.5 + 0.9));
    CHECK(straight.top == doctest::Approx(20.5));
    CHECK(straight.bottom > 22.5f);

    s.ground.clear();
    s.pictures.on_ground(s.thing, {1176, FENCE_NORTH | FENCE_WEST, 0, 0}, Shadows::foot_of(20, 20), Shadows::ORIGIN, 0,
                         sun);
    REQUIRE(s.ground.vertices().size() == 8);
    CHECK(s.ground.vertices()[0].r == FENCE_NORTH);
    CHECK(s.ground.vertices()[4].r == FENCE_WEST);
    const Box north = Shadows::tiles(s.ground), west = Shadows::tiles(s.ground, 4);
    CHECK(north.left == doctest::Approx(20.5 - 0.6)); /* to its tile's side */
    CHECK(north.right == doctest::Approx(20.5 + 0.1));
    CHECK(west.top == doctest::Approx(20.5 - 0.6));
    CHECK(west.left == doctest::Approx(20.5));
    CHECK(west.right == doctest::Approx(20.5)); /* the light runs along it */
}

TEST_CASE("shadow pictures: one that goes up a wall covers the side of it, over what is drawn there already")
{
    Shadows s;
    const Foot wall = Shadows::foot_of(22, 20);

    s.frame.blend = Blend::Add;
    s.pictures.on_wall(s.thing, {5000, 0, 0, 0}, Shadows::foot_of(20, 20), Shadows::ORIGIN, 2, {22, 20, false, 40});
    s.pictures.on_wall(s.thing, {5000, 0, 0, 0}, Shadows::foot_of(20, 20), Shadows::ORIGIN, 2, {22, 20, true, 40});
    CHECK(s.ground.vertices().empty());
    REQUIRE(s.frame.vertices().size() == 8);
    CHECK(s.frame.blend == Blend::Add);
    CHECK(s.frame.program == Program::Sprites);
    CHECK(s.frame.batches()[0].program == Program::WallShadows);
    CHECK(s.frame.batches()[0].blend == Blend::Multiply);
    for (int side = 0; side < 2; side++) {
        const auto at = s.frame.vertices().begin() + 4 * side;
        const Box b = box_of(std::vector<QuadBatch::Vertex>(at, at + 4));

        CHECK(b.left == (float)(wall.x - (side ? 0 : 16)));
        CHECK(b.right == (float)(wall.x + (side ? 16 : 0)));
        CHECK(b.bottom >= (float)wall.y);
        CHECK(b.top <= (float)(wall.y - 40 - 8));
        CHECK(at->g == 22);
        CHECK(at->b == 20);
        CHECK(at->a == (side ? 2 : 1));
        CHECK(at->fx == 2);
        CHECK(at->stand_x == 20.5f);
    }
}

TEST_CASE("shadow pictures: what does not touch the canvas is left out, zoomed or not")
{
    Shadows s;
    const float sun[4] = {0, -1, 1};
    const Foot foot = Shadows::foot_of(20, 20); /* 940, 500; the shadow goes to the upper right */
    auto drawn = [&](float w, float h) {
        s.ground.clear();
        s.frame.clear();
        s.ground.canvas_w = s.frame.canvas_w = w;
        s.ground.canvas_h = s.frame.canvas_h = h;
        s.pictures.on_ground(s.thing, {5000, 0, 0, 0}, foot, Shadows::ORIGIN, 0, sun);
        s.pictures.on_wall(s.thing, {5000, 0, 0, 0}, foot, Shadows::ORIGIN, 0, {20, 20, false, 40});
        return std::pair(!s.ground.vertices().empty(), !s.frame.vertices().empty());
    };

    CHECK(drawn(1920, 1080) == std::pair(true, true));
    CHECK(drawn(900, 1080) == std::pair(false, false));
    CHECK(drawn(935, 1080) == std::pair(true, true)); /* a part of each */
    CHECK(drawn(1920, 440) == std::pair(false, false));
    s.ground.zoom = s.frame.zoom = 3;
    s.ground.zoom_x = s.frame.zoom_x = 960;
    s.ground.zoom_y = s.frame.zoom_y = 540;
    CHECK(drawn(1920, 1080) == std::pair(true, true));
    s.ground.zoom_x = s.frame.zoom_x = 1920; /* far beyond the left edge */
    CHECK(drawn(1920, 1080) == std::pair(false, false));
    s.ground.zoom_x = s.frame.zoom_x = 960;
    s.ground.zoom_y = s.frame.zoom_y = 1080; /* and the upper one */
    CHECK(drawn(1920, 1080) == std::pair(false, false));
}
