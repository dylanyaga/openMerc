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
 * What really comes out of the GPU renderer and the SDL platform: the client's
 * own ones, on SDL's "offscreen" screen and Mesa's software Vulkan (lavapipe),
 * so neither a display nor a graphics card is needed (tests/picture/run.sh).
 * The pictures drawn are small ones the test makes itself; each case reads the
 * canvas back and says what must be where. The game's art is not looked at.
 */
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "core/compat.h"
#include "core/client.h"
#include "core/common.h"
#include "app/app.h"
#include "app/client_root.h"
#include "game/iso.h"
#include "game/layout.h"
#include "gfx/fx_bits.h"
#include "gfx/gpu_renderer.h"
#include "platform/keys.h"
#include "platform/platform_sdl.h"
#include "Common/spell_visuals.h"

namespace fs = std::filesystem;

namespace {

constexpr int W = 800, H = 600;

/* the real platform with a clock the test sets */
struct TestPlatform final : SdlPlatform {
    unsigned now = 1000;
    unsigned int ticks_ms(void) override
    {
        return now;
    }
};

TestPlatform *platform;
GpuRenderer *screen;

/* a finished frame */
struct Frame {
    int w = 0, h = 0;
    std::vector<unsigned char> rgb;
    color_t at(int x, int y) const
    {
        if (x < 0 || y < 0 || x >= w || y >= h) {
            FAIL("outside the canvas: " << x << ", " << y);
        }
        const unsigned char *p = &rgb[((size_t)y * (size_t)w + (size_t)x) * 3];
        return ::rgb(p[0], p[1], p[2]);
    }
    int bright(int x, int y) const
    {
        const color_t c = at(x, y);
        return (int)((c >> 16 & 255) + (c >> 8 & 255) + (c & 255));
    }
};

Frame shot(const std::function<void(Renderer &)> &draw)
{
    Frame p;

    draw(*screen);
    screen->flip();
    p.w = screen->width();
    p.h = screen->height();
    REQUIRE(screen->read_canvas(p.rgb));
    REQUIRE(p.rgb.size() == (size_t)p.w * (size_t)p.h * 3);
    return p;
}

struct Box {
    int x0 = 99999, y0 = 99999, x1 = -1, y1 = -1, count = 0;
    bool inside(int x, int y, int w, int h) const
    {
        return x0 >= x && y0 >= y && x1 < x + w && y1 < y + h;
    }
};

/* where two frames differ */
Box difference(const Frame &a, const Frame &b)
{
    Box box;

    REQUIRE(a.rgb.size() == b.rgb.size());
    for (int y = 0; y < a.h; y++) {
        for (int x = 0; x < a.w; x++) {
            if (memcmp(&a.rgb[((size_t)y * (size_t)a.w + (size_t)x) * 3],
                       &b.rgb[((size_t)y * (size_t)a.w + (size_t)x) * 3], 3)) {
                box.x0 = min(box.x0, x), box.x1 = max(box.x1, x);
                box.y0 = min(box.y0, y), box.y1 = max(box.y1, y);
                box.count++;
            }
        }
    }
    return box;
}

/* a picture file of the test's own: colour(x, y) as 0xAARRGGBB */
void write_png(const std::string &name, int w, int h, const std::function<unsigned(int, int)> &colour)
{
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ARGB8888);

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            ((unsigned *)((unsigned char *)s->pixels + (size_t)y * (size_t)s->pitch))[x] = colour(x, y);
        }
    }
    fs::create_directories(fs::path("sprites/" + name).parent_path());
    SDL_SavePNG(s, ("sprites/" + name + ".png").c_str());
    SDL_DestroySurface(s);
}

/* The names of the numbers; read_sprites() has the client read them. The renderer has a place for each number there is as
   it begins, so there is one above all that the cases use. */
std::map<int, std::string> &sprite_names()
{
    static std::map<int, std::string> names = {{9999, "things/no_file"}};

    return names;
}

void write_sprite(int number, int w, int h, const std::function<unsigned(int, int)> &colour)
{
    sprite_names()[number] = "things/s" + std::to_string(number);
    write_png(sprite_names()[number], w, h, colour);
}

bool read_sprites()
{
    std::string err;

    if (!app().sprites.load("sprites", err, sprite_names())) {
        fprintf(stderr, "picture tests: %s\n", err.c_str());
        return false;
    }
    return true;
}

constexpr unsigned SOLID = 0xFF000000u;
constexpr color_t TOP_LEFT = 0xC02010, TOP_RIGHT = 0x10A030, BOTTOM_LEFT = 0x2030B0, GREY = 0x808080;

/* the sprites: QUARTERS has a colour in each quarter, the last one is not there; the others are plain */
enum : int {
    QUARTERS = 100,
    SIGN = 105,  /* a board on two posts */
    PLAIN = 101, /* grey */
    TALL = 102,  /* grey, six tiles high: a wall or a tree */
    BLOCK = 103, /* grey, as large as a wall */
    SHORT = 104, /* somebody a tile and a half high */
    PERSON = 3000,
    MISSING = 400
};

void write_pictures()
{
    write_sprite(QUARTERS, 32, 32, [](int x, int y) {
        return y < 16 ? SOLID | (x < 16 ? TOP_LEFT : TOP_RIGHT) : x < 16 ? SOLID | BOTTOM_LEFT : 0u;
    });
    write_sprite(PLAIN, 32, 32, [](int, int) { return SOLID | GREY; });
    write_sprite(TALL, 32, 192, [](int, int) { return SOLID | GREY; });
    write_sprite(BLOCK, 32, 64, [](int, int) { return SOLID | GREY; });
    write_sprite(SHORT, 32, 64, [](int, int y) { return y >= 27 ? SOLID | GREY : 0u; });
    write_sprite(SIGN, 32, 64, [](int x, int y) { /* the board's rows 20..29, the posts to row 63 */
                                                  return y >= 20 && x >= 4 && x < 28 && (y < 30 || x < 7 || x >= 25)
                                                                 ? SOLID | GREY
                                                                 : 0u;
    });
    write_sprite(PERSON, 64, 64, [](int, int) { return SOLID | GREY; });
    for (int font = 1; font <= 4; font++) { /* glyph 'A' is a full block, every other one empty; half bright */
        write_png("interface/font." + std::to_string(font), 96 * 6, 11,
                  [](int x, int y) { return x / 6 == 'A' - 32 && y >= 1 && y < 10 ? SOLID | 0x804000u : 0u; });
    }
    write_png("interface/unknown", 32, 32, [](int, int) { return SOLID | 0xE03CC8u; });
    write_png("interface/stone_red", 8, 8, [](int x, int) { return SOLID | (x == 0 ? 0xFF0000u : 0x400000u); });
    write_png("interface/mark_offer", 4, 14, [](int, int) { return SOLID | 0x808080u; });
    write_png("interface/mark_answer", 10, 14, [](int, int) { return SOLID | 0xffffffu; });
    write_png("interface/stone_navy", 8, 8, [](int, int) { return SOLID | 0x000040u; });
    write_png("interface/border_top", 4, 2, [](int, int y) { return SOLID | (y ? 0x605000u : 0xC0A000u); });
}

/* the world's window as the game lays it out, its middle tile's foot at mid */
struct World {
    int xoff = WORLD_XOFF, yoff = 0;
    ui_point mid;
    World()
    {
        static cmap tiles[TILEX * TILEY];

        client().layout = Layout{};
        layout_modern(1024, 768);
        client().world.map = tiles;
        screen->resize(1024, 768, 1);
        mid = iso_foot(client().layout, TILEX / 2, TILEY / 2, xoff, yoff);
    }
    ~World()
    {
        client().world.map = nullptr;
        screen->end_world();
        screen->resize(W, H, 0);
    }
    /* a sprite on the middle tile */
    void put(Renderer &r, int nr, int effect = 0) const
    {
        r.sprite({nr, (unsigned)effect}, foot());
    }
    /* of the middle tile, or of another one of the window */
    Foot foot(int x = TILEX / 2, int y = TILEY / 2) const
    {
        const ui_point at = iso_foot(client().layout, x, y, xoff, yoff);
        return {at.x, at.y};
    }
    /* the world drawn zoomed about the middle tile's foot */
    WorldView zoomed(float zoom) const
    {
        return {zoom, mid.x, mid.y, 0, 0, foot(0, 0)};
    }
};

} // namespace

TEST_CASE("picture: a filled box has its colour to the last pixel and touches nothing else")
{
    const Frame p = shot([](Renderer &r) {
        r.fillrect(10, 20, 30, 40, 0x336699);
        r.fillrect(100, 100, 0, 50, COL_RED); /* no width: nothing */
    });

    CHECK(p.at(10, 20) == 0x336699);
    CHECK(p.at(39, 59) == 0x336699);
    CHECK(p.at(9, 20) == 0);
    CHECK(p.at(40, 59) == 0);
    CHECK(p.at(39, 60) == 0);
    CHECK(p.at(100, 120) == 0);
}

TEST_CASE("picture: a frame is one pixel wide, a dimmed box goes halfway to the colour, a bar lets a third through")
{
    const Frame p = shot([](Renderer &r) {
        r.showbox(10, 10, 20, 20, COL_YELLOW);
        r.fillrect(100, 0, 100, 50, 0xF06030);
        r.dimrect(100, 0, 50, 50, 0x000000);
        r.showbar(150, 0, 50, 50, 0x00FF00);
    });

    CHECK(p.at(10, 10) == COL_YELLOW);
    CHECK(p.at(30, 30) == COL_YELLOW);
    CHECK(p.at(11, 11) == 0);
    CHECK(p.at(31, 10) == 0);
    CHECK(std::abs(p.bright(120, 20) - (0xF0 + 0x60 + 0x30) / 2) <= 3);
    CHECK(std::abs((int)(p.at(170, 20) >> 16) - 0xF0 / 3) <= 2);
    CHECK(std::abs((int)(p.at(170, 20) >> 8 & 255) - (0x60 / 3 + 85)) <= 2);
}

TEST_CASE("picture: an icon lies where it is put, its holes let the ground through, and it can be larger")
{
    const Frame p = shot([](Renderer &r) {
        r.fillrect(0, 0, 200, 200, 0x111111);
        r.icon(QUARTERS, 50, 60);
        r.icon(QUARTERS, 100, 60, 0, 2);
        r.icon(MISSING, 0, 0);
        r.icon(0, 0, 0);
    });

    CHECK(p.at(50, 60) == TOP_LEFT);
    CHECK(p.at(66, 60) == TOP_RIGHT);
    CHECK(p.at(81, 75) == TOP_RIGHT);
    CHECK(p.at(50, 76) == BOTTOM_LEFT);
    CHECK(p.at(66, 76) == 0x111111);
    CHECK(p.at(49, 60) == 0x111111);
    CHECK(p.at(131, 91) == TOP_LEFT);
    CHECK(p.at(132, 91) == TOP_RIGHT);
    CHECK(p.at(163, 60) == TOP_RIGHT);
    CHECK(p.at(164, 60) == 0x111111);
    CHECK(p.at(0, 0) == 0x111111);
}

TEST_CASE("picture: a sprite's colour for the minimap is the average of the pixels that are there")
{
    CHECK(screen->get_avgcol(PLAIN) == GREY);
    CHECK(screen->get_avgcol(QUARTERS) ==
          rgb((0xC0 + 0x10 + 0x20) / 3, (0x20 + 0xA0 + 0x30) / 3, (0x10 + 0x30 + 0xB0) / 3));
    CHECK(screen->get_avgcol(0) == 0);
    CHECK(screen->get_avgcol(MISSING) == 0);
}

TEST_CASE("picture: what stands on a tile has its lower edge at the tile's foot, zoomed about the given point")
{
    World w;
    Frame p = shot([&](Renderer &r) { w.put(r, QUARTERS); });
    const int x = w.mid.x - 16, y = w.mid.y - 32;

    CHECK(p.at(x, y) == TOP_LEFT);
    CHECK(p.at(x + 31, y) == TOP_RIGHT);
    CHECK(p.at(x, y + 31) == BOTTOM_LEFT);
    CHECK(p.at(x - 1, y) == 0);
    CHECK(p.at(x, y + 32) == 0);

    p = shot([&](Renderer &r) {
        r.begin_world(w.zoomed(2.0f));
        w.put(r, QUARTERS);
        r.end_world();
        r.fillrect(0, 0, 5, 5, COL_RED); /* the windows are not zoomed */
    });
    CHECK(p.at(w.mid.x - 32, w.mid.y - 64) == TOP_LEFT);
    CHECK(p.at(w.mid.x + 31, w.mid.y - 64) == TOP_RIGHT);
    CHECK(p.at(w.mid.x - 33, w.mid.y - 64) == 0);
    CHECK(p.at(4, 4) == COL_RED);
    CHECK(p.at(5, 5) == 0);
}

TEST_CASE("picture: a shift moves the picture by its pixels, as much again when the world is zoomed")
{
    World w;

    for (const float zoom : {1.0f, 2.0f}) {
        const int z = (int)zoom;
        const Frame p = shot([&](Renderer &r) {
            r.begin_world(w.zoomed(zoom));
            r.sprite({QUARTERS, 0, 0, 0, 7, -20}, w.foot());
            r.end_world();
        });
        const int x = w.mid.x + (7 - 16) * z, y = w.mid.y - (32 + 20) * z;

        INFO("zoom ", zoom);
        CHECK(p.at(x, y) == TOP_LEFT);
        CHECK(p.at(x + 32 * z - 1, y) == TOP_RIGHT);
        CHECK(p.at(x, y + 32 * z - 1) == BOTTOM_LEFT);
        CHECK(p.at(x - 1, y) == 0);
        CHECK(p.at(x, y - 1) == 0);
        CHECK(p.at(x, y + 32 * z) == 0);
    }
}

TEST_CASE("picture: a world shown at half its size has every four pixels as one, none are left out")
{
    World w;
    constexpr int STRIPES = 5000; /* one light column, one dark one */

    write_sprite(STRIPES, 32, 32, [](int x, int) { return SOLID | (x % 2 ? 0xC0C0C0u : 0x000000u); });
    REQUIRE(read_sprites());
    const Frame p = shot([&](Renderer &r) {
        r.fillrect(0, 0, 1024, 768, COL_RED);
        r.begin_world(w.zoomed(0.5f));
        w.put(r, STRIPES);
        r.name("A", w.foot());
        r.end_world();
        r.fillrect(0, 0, 10, 10, COL_GREEN);
    });

    /* 16 x 16 over the foot, all of one grey */
    for (int dx : {-8, -3, 0, 7}) {
        for (int dy : {-16, -9, -1}) {
            CHECK(p.at(w.mid.x + dx, w.mid.y + dy) == 0x606060);
        }
    }
    CHECK(p.at(w.mid.x - 9, w.mid.y - 5) == COL_RED); /* what lies behind the world stays */
    CHECK(p.at(w.mid.x + 8, w.mid.y - 5) == COL_RED);
    CHECK(p.at(w.mid.x, w.mid.y) == COL_RED);
    CHECK(p.at(w.mid.x, w.mid.y - 32 + 4) == 0x804000); /* names are not made smaller */
    CHECK(p.at(5, 5) == COL_GREEN);
}

TEST_CASE("picture: it is darker with every light level")
{
    World w;
    int before = 1000;

    for (int light = 0; light < 16; light++) {
        const Frame p = shot([&](Renderer &r) { w.put(r, PLAIN, light); });
        const int now = p.bright(w.mid.x, w.mid.y - 16);
        CHECK(now < before);
        before = now;
    }
    CHECK(before > 0);
}

TEST_CASE("picture: the marks a sprite can carry each change its colour in their own way")
{
    World w;
    auto colour = [&](unsigned effect, int nr = PLAIN) {
        const Frame p = shot([&](Renderer &r) { w.put(r, nr, (int)effect); });
        return p.at(w.mid.x - 8, w.mid.y - 24);
    };
    auto red = [](color_t c) {
        return (int)(c >> 16 & 255);
    };
    auto green = [](color_t c) {
        return (int)(c >> 8 & 255);
    };
    auto blue = [](color_t c) {
        return (int)(c & 255);
    };
    const color_t plain = colour(0);

    CHECK(plain == GREY);
    CHECK(red(colour(FX_LIT)) == 255); /* twice as bright */
    const color_t chosen = colour(FX_SELECTED);
    CHECK(green(chosen) > red(chosen) + 100);
    CHECK(colour(FX_HIDDEN) == 0);
    const color_t stone = colour(FX_STONED, QUARTERS); /* no colour is left */
    CHECK(red(stone) == green(stone));
    CHECK(green(stone) == blue(stone));
    const color_t dark_sight = colour(FX_INFRARED);
    CHECK(red(dark_sight) > 0);
    CHECK(green(dark_sight) + blue(dark_sight) == 0);
    const color_t water = colour(FX_UNDERWATER);
    CHECK(blue(water) > red(water));
}

TEST_CASE("picture: an item can be see-through and coloured, the next one is as always")
{
    World w;
    auto colour = [&](int alpha, unsigned tint) {
        const Frame p = shot([&](Renderer &r) {
            r.sprite({PLAIN, 0, alpha, tint}, w.foot());
            r.icon(PLAIN, 0, 0);
        });
        CHECK(p.at(5, 5) == GREY);
        return p.at(w.mid.x, w.mid.y - 16);
    };

    CHECK(colour(0, 0) == GREY);
    CHECK(std::abs((int)(colour(128, 0) & 255) - 64) <= 1);
    CHECK(colour(0, 0xFF0000) == 0x800000);
}

TEST_CASE("picture: a sprite this client has no picture of is seen as such, no sprite is not")
{
    const int none = app().sprites.end();
    const Frame p = shot([none](Renderer &r) {
        r.icon(none, 100, 100);
        r.icon(none + 5000, 200, 100); /* somebody's next picture */
        r.icon(0, 300, 100);
    });

    CHECK(p.at(116, 116) == 0xE03CC8);
    CHECK(p.at(216, 116) == 0xE03CC8);
    CHECK(p.at(316, 116) != 0xE03CC8);
    CHECK(screen->shape(none).bottom < screen->shape(none).top); /* it throws no shadow */
}

TEST_CASE("picture: text, in the font's own colour or in one that is asked for, larger or half there")
{
    TextStyle blue, large, half;

    blue.color = 0x0000FF;
    large.scale = 3;
    half.alpha = 128;
    const Frame p = shot([&](Renderer &r) {
        r.puttext(10, 10, 1, "BAB");
        r.styled_text(100, 10, 1, blue, "A");
        r.styled_text(200, 10, 1, large, "BA");
        r.styled_text(300, 10, 1, half, "A");
        r.put_char(400, 10, 1, 200); /* no such letter, no such font */
        r.put_char(400, 10, 9, 'A');
        r.xputtext(500, 10, 2, "%c%s", 'B', "A");
    });

    CHECK(p.at(16, 10) == 0x804000);
    CHECK(p.at(21, 18) == 0x804000);
    CHECK(p.at(15, 10) == 0);
    CHECK(p.at(22, 10) == 0);
    CHECK(p.at(16, 19) == 0);
    CHECK(p.at(102, 12) == 0x000080); /* the font's shading in the colour */
    CHECK(p.at(217, 10) == 0);
    CHECK(p.at(218, 10) == 0x804000);
    CHECK(p.at(235, 36) == 0x804000);
    CHECK(p.at(236, 36) == 0);
    CHECK(std::abs((int)(p.at(302, 12) >> 16) - 64) <= 1);
    CHECK(p.at(402, 12) == 0);
    CHECK(p.at(506, 10) == 0x804000);
}

TEST_CASE("picture: a quest's mark stands in its colour over the name, each with its picture, and keeps its size too")
{
    World w;
    const Frame none = shot([](Renderer &) {});
    auto mark = [&](char what, color_t colour, float zoom) {
        return shot([&](Renderer &r) {
            r.begin_world(w.zoomed(zoom));
            r.mark(what, colour, w.foot());
            r.end_world();
        });
    };

    for (float zoom : {0.5f, 1.0f, 2.0f}) {
        const Box b = difference(none, mark('!', 0x0000FF, zoom)), answer = difference(none, mark('?', 0x0000FF, zoom));
        const int name = w.mid.y - (int)(64 * zoom); /* where a name's first line is */

        INFO(zoom);
        CHECK(b.x0 == w.mid.x - 2);
        CHECK(b.x1 == w.mid.x + 1);
        CHECK(b.y0 == name - 14);
        CHECK(b.y1 == name - 1);
        CHECK(answer.x0 == w.mid.x - 5);
        CHECK(answer.x1 == w.mid.x + 4);
    }
    CHECK(mark('!', 0x0000FF, 1.0f).at(w.mid.x, w.mid.y - 70) == 0x000080); /* the picture's shading in the colour */
    CHECK(mark('?', 0x00FF00, 1.0f).at(w.mid.x, w.mid.y - 70) == 0x00FF00);
}

TEST_CASE("picture: a name stands in the middle over its tile and keeps its size when the world is zoomed")
{
    World w;
    const Frame none = shot([](Renderer &) {});
    auto name = [&](const char *text, float zoom, int xoff) {
        const Frame p = shot([&](Renderer &r) {
            r.begin_world(w.zoomed(zoom));
            r.name(text, {w.foot().x + xoff, w.foot().y});
            r.end_world();
        });
        return difference(none, p);
    };
    const Box one = name("AAAA", 1.0f, 0), two = name("AAAA", 2.0f, 0);
    const std::string longest(20, 'A');
    const Box wide = name(longest.c_str(), 1.0f, 0);

    CHECK(one.x0 == w.mid.x - 12);
    CHECK(one.x1 == w.mid.x + 11);
    CHECK(one.y0 == w.mid.y - 64);
    CHECK(two.x1 - two.x0 + 1 == 24);
    CHECK(two.y0 == w.mid.y - 128);
    CHECK(wide.x0 == w.mid.x - 60);
    CHECK(wide.x1 == w.mid.x + 59);
    /* at the canvas's edge the letters that fit stay */
    const Box left = name("AAAA", 1.0f, -w.mid.x), right = name("AAAA", 1.0f, 1024 - w.mid.x);
    CHECK(left.x0 == 0);
    CHECK(left.x1 == 11);
    CHECK(right.x0 == 1024 - 12);
    CHECK(right.x1 == 1023);
}

TEST_CASE("picture: every sprite has its own picture, however many of its size there are")
{
    constexpr int FIRST = 4000, MANY = 300; /* more than one texture holds */

    for (int n = 0; n < MANY; n++) {
        const unsigned colour = SOLID | (unsigned)(n * 811 + 0x101010);
        write_sprite(FIRST + n, 16, 16, [&](int, int) { return colour; });
    }
    REQUIRE(read_sprites());
    const Frame p = shot([](Renderer &r) {
        for (int n = 0; n < MANY; n++) {
            r.icon(FIRST + n, n % 40 * 16, n / 40 * 16);
        }
    });
    int wrong = 0;

    for (int n = 0; n < MANY; n++) {
        wrong += p.at(n % 40 * 16 + 8, n / 40 * 16 + 8) != (color_t)(n * 811 + 0x101010);
    }
    CHECK(wrong == 0);

    shot([](Renderer &r) { /* a few of one size, a box between them: one call to the GPU */
                           for (int n = 0; n < 8; n++) {
                               r.icon(FIRST + n, n * 16, 0);
                               r.fillrect(n * 16, 20, 5, 5, COL_RED);
                           }
    });
    CHECK(screen->cost().draws == 1);
    CHECK(screen->cost().vertices == 16 * 4);
}

TEST_CASE("picture: a frame with more than there is room for shows what fitted")
{
    const Frame p = shot([](Renderer &r) {
        for (size_t n = 0; n < QuadBatch::MOST + 10; n++) {
            r.fillrect(10, 10, 20, 20, COL_RED);
        }
        r.fillrect(100, 100, 20, 20, COL_GREEN);
    });

    CHECK(p.at(15, 15) == COL_RED);
    CHECK(p.at(110, 110) == COL_BLACK);
    CHECK(p.at(400, 300) == COL_BLACK);
}

TEST_CASE("picture: the stone and the gold lines repeat over their box and end with it")
{
    const Frame p = shot([](Renderer &r) {
        r.stone_rect(Stone::Red, 100, 50, 20, 10);
        r.border_rect(Border::Top, 200, 50, 10, 2);
    });

    for (int x : {100, 108, 116}) {
        CHECK(p.at(x, 59) == 0xFF0000);
        CHECK(p.at(x + 1, 50) == 0x400000);
    }
    CHECK(p.at(120, 50) == 0);
    CHECK(p.at(100, 60) == 0);
    CHECK(p.at(209, 50) == 0xC0A000);
    CHECK(p.at(209, 51) == 0x605000);
    CHECK(p.at(210, 50) == 0);

    const Frame tiled = shot([](Renderer &r) { r.tile_sprite(QUARTERS); });
    CHECK(tiled.at(15, 0) == TOP_LEFT);
    CHECK(tiled.at(16, 0) == TOP_RIGHT);
    CHECK(tiled.at(0, 0) == TOP_LEFT); /* 32 x 32 each, up to the last pixel */
    CHECK(tiled.at(31, 0) == TOP_RIGHT);
    CHECK(tiled.at(32, 32) == TOP_LEFT);
    CHECK(tiled.at(W - 1, 576) == TOP_RIGHT);
    CHECK(tiled.at(768, H - 1) == BOTTOM_LEFT);
}

TEST_CASE("picture: the world is cut to the window's diamond, with stone round it")
{
    World w;
    const ui_rect &area = client().layout.world;
    const Frame p = shot([&](Renderer &r) {
        r.fillrect(area.x, area.y, area.w, area.h, COL_GREEN);
        r.view_mask(w.foot(0, 0), area.x, area.y, area.w, area.h);
    });
    const ui_point left = iso_foot(client().layout, VIEW_MARGIN, VIEW_MARGIN, w.xoff, w.yoff);

    CHECK(p.at(w.mid.x, w.mid.y - 8) == COL_GREEN);
    CHECK(p.at(area.x, area.y) == 0x000040);
    CHECK(p.at(area.x + area.w - 1, area.y + area.h - 1) == 0x000040);
    if (left.x > 40) { /* the diamond's left tip is on this canvas */
        CHECK(p.at(left.x - 30, left.y - 8) == 0x000040);
        CHECK(p.at(left.x + 20, left.y - 8) == COL_GREEN);
    }
}

TEST_CASE("weather: each kind is seen where there is some and leaves the rest of the world alone")
{
    World w;
    static unsigned char none[TILEX * TILEY], half[TILEX * TILEY], bright[TILEX * TILEY], roof[TILEX * TILEY];
    const ui_rect &area = client().layout.world;
    /* some of it over the right half: the tiles with x + y large */
    for (int y = 0; y < TILEY; y++) {
        for (int x = 0; x < TILEX; x++) {
            half[x + y * TILEX] = x + y > TILEX + 6 ? 255 : 0;
            roof[x + y * TILEX] = 255;
        }
    }
    auto draw = [&](Weather what, const unsigned char *amount, const unsigned char *shelter, unsigned now) {
        platform->now = now;
        return shot([&](Renderer &r) {
            r.fillrect(area.x, area.y, area.w, area.h, 0x506070);
            r.weather(what, {amount, bright, shelter}, w.foot(0, 0));
        });
    };
    static const char *const names[] = {"fog",  "clouds",      "puddles", "rain",  "rings",
                                        "snow", "snow ground", "embers",  "glints"};

    for (int k = (int)Weather::Fog; k <= (int)Weather::Glints; k++) {
        const Weather what = (Weather)k;
        Box seen;
        int over_dry = 0, moved = 0;
        Frame last;
        INFO(std::string(names[k]));
        for (unsigned now : {1000u, 1700u, 2300u, 3100u}) {
            const Frame dry = draw(what, none, none, now), wet = draw(what, half, none, now);
            const Box d = difference(dry, wet);

            seen.count += d.count;
            /* well left of the first tile that has any there is nothing (the edge is soft) */
            for (int y = area.y; y < area.y + area.h; y += 3) {
                for (int x = area.x; x < w.mid.x - 60; x += 3) {
                    over_dry += wet.at(x, y) != 0x506070;
                }
            }
            if (last.w) {
                moved += difference(last, wet).count > 0;
            }
            last = wet;
        }
        CHECK(seen.count > 100);
        CHECK(over_dry == 0);
        if (what != Weather::Puddles && what != Weather::SnowGround) {
            CHECK(moved > 0); /* it is never still */
        }
        const Frame dry = draw(what, none, none, 1000), indoors = draw(what, half, roof, 1000);
        CHECK(difference(dry, indoors).count * 20 <= seen.count);
    }
    platform->now = 1000;
}

namespace {

/* the weather over a grey thing six tiles high on the middle tile, and over the same ground without it. A tile's row
   is how much nearer to the viewer it lies than the middle one: 8 pixels lower on the screen for each */
struct BehindThings {
    static constexpr color_t GROUND = 0x506070;
    World w;
    unsigned char amount[TILEX * TILEY], bright[TILEX * TILEY] = {}, shelter[TILEX * TILEY] = {};
    float zoom = 1.0f;
    int alpha = 0, shift_y = 0;

    BehindThings()
    {
        memset(amount, 255, sizeof amount);
    }
    ~BehindThings()
    {
        platform->now = 1000;
    }
    static int row(int n)
    {
        return n % TILEX - n / TILEX - (TILEX / 2 - TILEY / 2);
    }
    Frame draw(Weather what, bool thing, unsigned now = 1000)
    {
        const ui_rect &area = client().layout.world;

        platform->now = now;
        return shot([&](Renderer &r) {
            r.fillrect(area.x, area.y, area.w, area.h, GROUND);
            r.begin_world(w.zoomed(zoom));
            if (thing) {
                r.sprite({TALL, 0, alpha, 0, 0, shift_y}, w.foot());
            }
            r.weather(what, {amount, bright, shelter}, w.foot(0, 0));
            r.end_world();
        });
    }
    /* the most a colour channel is off, over a line across x pixels beside the thing's middle and up pixels over its
       foot (the fog's own noise is one step) */
    int off(const Frame &p, int x, int up, color_t from) const
    {
        int most = 0;

        for (int dx = -4; dx <= 4; dx++) {
            const color_t c = p.at(w.mid.x + (int)((float)(x + dx) * zoom), w.mid.y - (int)((float)up * zoom));

            for (int shift : {0, 8, 16}) {
                most = max(most, std::abs((int)(c >> shift & 255) - (int)(from >> shift & 255)));
            }
        }
        return most;
    }
};

} // namespace

TEST_CASE("weather: fog lies behind a wall, whose own tile it does not reach, up to the wall's top")
{
    BehindThings s;

    s.shelter[TILEX / 2 + TILEY / 2 * TILEX] = 255;
    for (float zoom : {1.0f, 2.0f}) {
        s.zoom = zoom;
        const Frame p = s.draw(Weather::Fog, true);

        for (int up : {20, 60, 100, 140, 180}) {
            INFO("zoom ", zoom, ", ", up, " pixels up");
            CHECK(s.off(p, 0, up, GREY) <= 1);
            CHECK(s.off(p, up < 40 ? 60 : 26, up, BehindThings::GROUND) > 20); /* the ground beside it is misted */
        }
    }
    s.zoom = 1.0f;
    s.alpha = 60; /* what is hardly there hides nothing */
    const Frame misted = s.draw(Weather::Fog, true);
    memset(s.amount, 0, sizeof s.amount);
    const color_t without = s.draw(Weather::Fog, true).at(s.w.mid.x, s.w.mid.y - 100);
    CHECK(s.off(misted, 0, 100, without) > 20);
}

TEST_CASE("weather: a tall thing is as misty as the place it stands on, not as the ground it hides")
{
    BehindThings s;

    for (int n = 0; n < TILEX * TILEY; n++) {
        s.amount[n] = BehindThings::row(n) >= -8 ? 255 : 0; /* where it stands, not far behind it */
    }
    Frame p = s.draw(Weather::Fog, true);
    CHECK(s.off(p, 0, 170, GREY) > 20);
    CHECK(s.off(p, 40, 170, BehindThings::GROUND) <= 1);

    for (unsigned char &a : s.amount) {
        a = (unsigned char)(255 - a); /* only far behind it */
    }
    p = s.draw(Weather::Fog, true);
    CHECK(s.off(p, 0, 170, GREY) <= 1);
    CHECK(s.off(p, 40, 170, BehindThings::GROUND) > 20);
}

TEST_CASE("weather: a thing that is drawn higher than its place has the weather of its place")
{
    BehindThings s;

    s.shift_y = -20;
    s.shelter[TILEX / 2 + TILEY / 2 * TILEX] = 255; /* under a roof: no fog on it, however high it hangs */
    const Frame p = s.draw(Weather::Fog, true);

    CHECK(s.off(p, 0, 40, GREY) <= 1);
    CHECK(s.off(p, 0, 205, GREY) <= 1);
    CHECK(s.off(p, 26, 205, BehindThings::GROUND) > 20);
}

TEST_CASE("weather: what falls or rises behind a thing is hidden by it, what does so in front of it is seen")
{
    BehindThings s;
    /* nothing is seen higher over the place it belongs to than this, so over the thing's upper part all is behind */
    constexpr int HIGHEST = 140, TOP = 192;

    for (Weather what : {Weather::Rain, Weather::Snow, Weather::Embers, Weather::Glints}) {
        int hidden = 0, bare = 0, in_front = 0;

        INFO("weather ", (int)what);
        for (unsigned now = 1000; now < 5000; now += 190) {
            const Frame thing = s.draw(what, true, now), ground = s.draw(what, false, now);

            for (int up = 1; up <= TOP; up++) {
                for (int x = -16; x < 16; x++) {
                    const int px = s.w.mid.x + x, py = s.w.mid.y - up;

                    if (up > HIGHEST) {
                        hidden += thing.at(px, py) != GREY;
                        bare += ground.at(px, py) != BehindThings::GROUND;
                    } else {
                        in_front += thing.at(px, py) != GREY;
                    }
                }
            }
        }
        CHECK(hidden == 0);
        CHECK(bare > 20);
        CHECK(in_front > 20);
    }
}

TEST_CASE("weather: a puddle shows who stands over it, dry ground does not")
{
    World w;
    static unsigned char wet[TILEX * TILEY], none[TILEX * TILEY];
    const ui_rect &area = client().layout.world;
    memset(wet, 255, sizeof wet);
    auto draw = [&](const unsigned char *amount, int wetness, bool person) {
        return shot([&](Renderer &r) {
            r.fillrect(area.x, area.y, area.w, area.h, 0x506070);
            r.weather(Weather::Puddles, {amount, none, none}, w.foot(0, 0));
            if (person) {
                r.reflection({PERSON}, w.foot(), wetness);
            }
        });
    };
    const Box mirrored = difference(draw(wet, 255, false), draw(wet, 255, true));

    CHECK(mirrored.count > 50);
    CHECK(mirrored.inside(w.mid.x - 32, w.mid.y - 1, 64, 64)); /* below the feet */
    CHECK(difference(draw(none, 1, false), draw(none, 1, true)).count < mirrored.count / 10);
}

TEST_CASE("spells: each of their shapes is seen round the character, in front of him and behind")
{
    World w;
    const ui_rect &area = client().layout.world;
    auto spell = [&](int kind, int age16, bool front) {
        auto draw = [&](bool on) {
            return shot([&](Renderer &r) {
                r.fillrect(area.x, area.y, area.w, area.h, 0x303030);
                if (on) {
                    r.spell(kind, age16, front, w.foot(), PERSON);
                }
            });
        };
        return difference(draw(false), draw(true));
    };

    /* the circle and the glow, the glowing edge, the electricity, the fire, the falling sparks */
    for (int kind :
         {SPELL_VISUAL_PROTECT, SPELL_VISUAL_ENHANCE, SPELL_VISUAL_STUN, SPELL_VISUAL_BLAST, SPELL_VISUAL_CURSE}) {
        for (bool front : {false, true}) {
            const Box b = spell(kind, 200, front);

            INFO("kind ", kind);
            CHECK(b.count > 50);
            CHECK(b.inside(w.mid.x - 120, w.mid.y - 260, 240, 340));
        }
    }
    CHECK(spell(SPELL_VISUAL_NONE, 200, true).count == 0);
}

namespace {

/* a field of floor lit by the test's own lamps. Places are tiles of the window with their fractions, (28, 28) is the
   middle tile's corner */
struct LitField {
    World w;
    std::vector<unsigned char> tiles = std::vector<unsigned char>(TILEX * TILEY * 4);
    std::vector<LightSource> lamps;
    int still = -1; /* all of them */
    float sun = 0, sun_x = 0, sun_y = 1, slope = 1;

    LitField()
    {
        for (int n = 0; n < TILEX * TILEY; n++) {
            tiles[(size_t)n * 4 + 2] = 255; /* no clouds */
        }
    }
    void wall(int x, int y)
    {
        tiles[(size_t)(x + y * TILEX) * 4 + 1] = (unsigned char)(44 / 19.6 / 8 * 255);
    }
    Frame picture(const std::function<void(Renderer &)> &shadows = {},
                  const std::function<void(Renderer &)> &things = {})
    {
        static unsigned int version = 0;

        version++;
        return shot([&](Renderer &r) {
            r.begin_world({1, w.mid.x, w.mid.y, 0, 0, w.foot(0, 0)});
            r.light({tiles.data(), version, sun_x, sun_y, slope, sun, 0xFFFFFF, lamps.data(), (int)lamps.size(),
                     still < 0 ? (int)lamps.size() : still});
            if (shadows) {
                shadows(r);
            }
            for (int y = 36; y >= 20; y--) {
                for (int x = 20; x <= 36; x++) {
                    r.floor(PLAIN, FX_LIGHTED, w.foot(x, y));
                }
            }
            if (things) {
                things(r);
            }
            r.end_world();
        });
    }
    /* the brightness of the ground there */
    int ground(const Frame &p, float x, float y) const
    {
        const Foot first = w.foot(0, 0);

        return p.bright((int)std::lround((float)first.x + 16 * (x + y - 1)),
                        (int)std::lround((float)first.y + 8 * (x - y) - 8));
    }
};

} // namespace

TEST_CASE("picture: a point is on a sprite where its picture is, and between the posts of a sign")
{
    shot([](Renderer &r) {
        CHECK(r.on_sprite(SIGN, 0, -40, 0)); /* the board */
        CHECK(r.on_sprite(SIGN, 0, -5, 0));  /* between the posts */
        CHECK(r.on_sprite(SIGN, -12, -1, 0));
        CHECK(!r.on_sprite(SIGN, -13, -1, 0));
        CHECK(r.on_sprite(SIGN, -14, -1, 2));
        CHECK(!r.on_sprite(SIGN, -15, -1, 2));
        CHECK(r.on_sprite(SIGN, 11, -1, 0));
        CHECK(!r.on_sprite(SIGN, 12, -1, 0));
        CHECK(!r.on_sprite(SIGN, 0, 0, 0)); /* below it */
        CHECK(!r.on_sprite(SIGN, 0, -45, 0));
        CHECK(r.on_sprite(SIGN, 0, -46, 2));
        CHECK(!r.on_sprite(SIGN, 0, -47, 2));
        CHECK(r.on_sprite(PERSON, -32, -64, 0)); /* two tiles wide: its middle is over the foot */
        CHECK(!r.on_sprite(0, 0, -5, 2));
    });
}

TEST_CASE("picture: the ground is as bright as the server's level for so much light says")
{
    LitField f;
    static constexpr struct {
        int light, level;
    } steps[] = {{64, 0}, {32, 3}, {16, 7}, {8, 11}, {0, 15}};

    for (const auto &[light, level] : steps) {
        for (int n = 0; n < TILEX * TILEY; n++) {
            f.tiles[(size_t)n * 4] = (unsigned char)(light * 255 / 64);
        }
        const int now = f.ground(f.picture(), 28.5f, 28.5f);
        const Frame as_told = shot([&](Renderer &r) { f.w.put(r, PLAIN, level); });

        CHECK(std::abs(now - as_told.bright(f.w.mid.x, f.w.mid.y - 16)) <= 12);
    }
}

TEST_CASE("picture: a wall keeps a lamp's light and the sun's from the ground behind it, not from that beside it")
{
    for (const bool by_sun : {false, true}) {
        LitField f;

        if (by_sun) {
            f.sun = 60, f.sun_x = 0, f.sun_y = -1;
        } else {
            f.lamps = {{28.5f, 24.5f, 1.5f, 200, 0xFFFFFF}};
        }
        const Frame open = f.picture();
        f.wall(28, 26);
        const Frame shut = f.picture();

        INFO("the sun: ", by_sun);
        CHECK(f.ground(shut, 28.5f, 27.6f) < f.ground(open, 28.5f, 27.6f) * 3 / 4);
        CHECK(f.ground(shut, 28.5f, 25.5f) == f.ground(open, 28.5f, 25.5f));
        CHECK(f.ground(shut, 31.5f, 27.6f) == f.ground(open, 31.5f, 27.6f));
    }
}

TEST_CASE("picture: under a roof the sun does not shine")
{
    LitField f;

    f.sun = 60;
    f.slope = 2;
    for (int y = 26; y <= 30; y++) {
        for (int x = 26; x <= 30; x++) {
            f.tiles[(size_t)(x + y * TILEX) * 4 + 3] = TILE_ROOF;
        }
    }
    const Frame p = f.picture();
    CHECK(f.ground(p, 28.5f, 28.5f) < f.ground(p, 24.5f, 24.5f) / 2);
}

TEST_CASE("picture: a thing's shadow lies on the side away from the lamp, and each lamp makes its own")
{
    LitField f;
    const Foot foot = f.w.foot(28, 28);

    f.lamps = {{28.5f, 25.5f, 3, 200, 0xFFFFFF}};
    const Frame none = f.picture(), one = f.picture([&](Renderer &r) { r.shadow({PERSON}, foot, 0); });
    CHECK(f.ground(one, 28.5f, 29.6f) < f.ground(none, 28.5f, 29.6f));
    CHECK(f.ground(one, 28.5f, 27) == f.ground(none, 28.5f, 27));
    CHECK(f.ground(one, 32.5f, 28.5f) == f.ground(none, 32.5f, 28.5f));

    /* two shadows of the same are no darker than one */
    const Frame twice = f.picture([&](Renderer &r) {
        r.shadow({PERSON}, foot, 0);
        r.shadow({PERSON}, foot, 0);
    });
    CHECK(difference(one, twice).count == 0);

    f.lamps.push_back({25.5f, 28.5f, 3, 200, 0xFFFFFF});
    const Frame both_none = f.picture(), both = f.picture([&](Renderer &r) {
        r.shadow({PERSON}, foot, 0);
        r.shadow({PERSON}, foot, 1);
    });
    CHECK(f.ground(both, 28.5f, 29.6f) < f.ground(both_none, 28.5f, 29.6f));
    CHECK(f.ground(both, 29.6f, 28.5f) < f.ground(both_none, 29.6f, 28.5f));
    /* the light of the other one is in it */
    CHECK(f.ground(both, 28.5f, 29.6f) > f.ground(one, 28.5f, 29.6f));
    /* from what is not there: nothing */
    CHECK(difference(both_none, f.picture([&](Renderer &r) {
              r.shadow({MISSING}, foot, 0);
              r.shadow({PERSON}, foot, 2);
          })).count == 0);
}

TEST_CASE("picture: a shadow goes on up the wall behind the thing, no higher than the thing and the light say")
{
    LitField f;
    const Foot person = f.w.foot(28, 27);
    auto wall = [&](bool shadow) {
        return f.picture({}, [&](Renderer &r) {
            WorldSprite w = {BLOCK, FX_LIGHTED};

            w.block = 44;
            r.sprite(w, f.w.foot());
            if (shadow) {
                r.shadow_on_wall({SHORT}, person, 0, 28, 28, false, 44);
            }
        });
    };

    f.wall(28, 28);
    f.lamps = {{28.5f, 24.5f, 2.2f, 200, 0xFFFFFF}}; /* over the head of who is a tile and a half high */
    const Frame none = wall(false), p = wall(true);
    const Box b = difference(none, p);
    const int x = f.w.mid.x - 8, foot = f.w.mid.y - 4; /* the middle of the side that looks to the lamp */

    CHECK(p.bright(x, foot - 4) < none.bright(x, foot - 4) * 9 / 10);
    CHECK(p.at(x, foot - 40) == none.at(x, foot - 40));
    CHECK(b.inside(f.w.mid.x - 16, f.w.mid.y - 60, 16, 60)); /* not on its other side, nor on the ground */
    /* to the last pixel over the ground */
    CHECK(p.bright(f.w.mid.x - 1, f.w.mid.y - 1) < none.bright(f.w.mid.x - 1, f.w.mid.y - 1));
}

TEST_CASE("picture: the corner of a fence throws the shadow of its own two lines up a wall, not that of a straight one")
{
    enum : int {
        CORNER = FENCE_NORTH | FENCE_EAST,
        STRAIGHT = FENCE_NORTH | FENCE_SOUTH
    };
    LitField f;
    const Foot before_it = f.w.foot(28, 27);
    const auto wall = [&](int fence) {
        return f.picture({}, [&](Renderer &r) {
            WorldSprite w = {BLOCK, FX_LIGHTED};

            w.block = 44;
            r.sprite(w, f.w.foot());
            if (fence) {
                r.shadow_on_wall({SHORT, fence}, before_it, 0, 28, 28, false, 44);
            }
        });
    };
    /* on the wall's left side, over its foot: further north, further south */
    const auto north = [&](const Frame &p) {
        return p.bright(f.w.mid.x - 12, f.w.mid.y - 12);
    };
    const auto south = [&](const Frame &p) {
        return p.bright(f.w.mid.x - 5, f.w.mid.y - 8);
    };

    f.wall(28, 28);
    f.lamps = {{28.5f, 24.5f, 2.2f, 200, 0xFFFFFF}}; /* right before the fence */
    const Frame none = wall(0), corner = wall(CORNER), straight = wall(STRAIGHT);

    CHECK(north(corner) < north(none) * 9 / 10);
    CHECK(south(corner) == south(none));
    CHECK(north(straight) < north(none) * 9 / 10);
    CHECK(south(straight) < south(none) * 9 / 10);

    f.lamps = {{24.5f, 26.5f, 2.2f, 200, 0xFFFFFF}}; /* from the side: the line that goes to the wall is between */
    CHECK(south(wall(CORNER)) < south(wall(0)) * 9 / 10);
    CHECK(south(wall(STRAIGHT)) == south(wall(0)));
}

TEST_CASE("picture: a lit room shines out of its window, onto the ground before it and in the window's hole")
{
    LitField f;
    auto is = [&](int x, int y, int what) {
        f.tiles[(size_t)(x + y * TILEX) * 4 + 3] = (unsigned char)what;
    };
    auto picture = [&](int in_the_wall) { /* an arch is two tiles wide, its middle nearly between them */
                                          is(27, 28, in_the_wall);
                                          is(28, 28, in_the_wall);
                                          return f.picture({}, [&](Renderer &r) {
                                              WorldSprite w = {BLOCK, FX_LIGHTED};

                                              w.block = 44;
                                              r.sprite(w, f.w.foot());
                                          });
    };

    for (int x = 20; x <= 36; x++) { /* the room is behind the wall, seen from the street */
        f.wall(x, 28);
        for (int y = 29; y < 36; y++) {
            is(x, y, TILE_ROOF);
        }
    }
    f.lamps = {{27.9f, 32.5f, 1.8f, 250, 0xFFFFFF}};
    const Frame shut = picture(0), open = picture(TILE_WINDOW);
    const int before = f.ground(open, 27.9f, 26.5f);

    CHECK(before > f.ground(shut, 27.9f, 26.5f) * 3 / 2);
    CHECK(before > f.ground(open, 26.3f, 26.5f) * 5 / 4); /* as wide as the arch, not as its tiles */
    CHECK(before > f.ground(open, 27.9f, 27.8f) * 5 / 4); /* the sill keeps it from the strip below */
    /* the hole of a painted arch: the picture's column 3 and row 25 (it is the right half); the sill 12 rows below */
    const int x = f.w.mid.x - 13, y = f.w.mid.y - 39;

    CHECK(open.bright(x, y) > shut.bright(x, y) * 3 / 2);
    CHECK(open.bright(x, y + 12) > shut.bright(x, y + 12) * 5 / 4);
    CHECK(open.bright(x, y + 12) < open.bright(x, y) * 9 / 10);
    CHECK(std::abs(open.bright(x, y + 28) - shut.bright(x, y + 28)) <= 12); /* the wall round it stays as it is */
    for (int n = 0; n < TILEX * TILEY; n++) {                               /* a lamp in the open does not gain */
        f.tiles[(size_t)n * 4 + 3] = 0;
    }
    is(27, 28, TILE_WINDOW);
    is(28, 28, TILE_WINDOW);
    CHECK(f.ground(f.picture(), 27.9f, 26.5f) < before);
}

TEST_CASE("picture: a window's wall that is lowered has no hole any more: its top is as bright as that of any wall")
{
    LitField f;
    const auto picture = [&](int in_the_wall, int high) {
        f.tiles[(size_t)(28 + 28 * TILEX) * 4 + 3] = (unsigned char)in_the_wall;
        return f.picture({}, [&](Renderer &r) {
            WorldSprite w = {BLOCK, FX_LIGHTED};

            w.block = high;
            r.sprite(w, f.w.foot());
        });
    };
    const auto darker = [&](const Frame &a, const Frame &b,
                            int rows) { /* pixels of the block, from its foot up */
                                        int n = 0;

                                        for (int y = 0; y < rows; y++) {
                                            for (int x = -16; x < 16; x++) {
                                                n += a.bright(f.w.mid.x + x, f.w.mid.y - 1 - y) <
                                                     b.bright(f.w.mid.x + x, f.w.mid.y - 1 - y);
                                            }
                                        }
                                        return n;
    };

    for (int n = 0; n < TILEX * TILEY; n++) {
        f.tiles[(size_t)n * 4] = 128; /* light from everywhere, the same on every tile */
    }
    for (int x = 20; x <= 36; x++) {
        f.wall(x, 28);
    }
    CHECK(darker(picture(TILE_WINDOW | TILE_HOLE, 44), picture(0, 44), 60) > 100); /* standing it has one */
    CHECK(darker(picture(TILE_WINDOW | TILE_HOLE, 4), picture(0, 4), 20) == 0);
}

TEST_CASE("picture: by day a carried light leaves the shadows in the sun as they are, and lights the shade of a wall")
{
    LitField f;
    const Foot foot = f.w.foot(28, 28);
    const auto carries = [&](float in_sun) {
        f.lamps = {{28.5f, 28.5f, 1.4f, 44, 0xFFFFFF, in_sun}};
    };
    const auto shadow = [&] { /* how much darker the ground is in his shadow */
                              const Frame with = f.picture([&](Renderer &r) { r.shadow({PERSON}, foot, -1); });
                              return f.ground(f.picture(), 28.5f, 29.6f) - f.ground(with, 28.5f, 29.6f);
    };

    f.sun = 55, f.sun_y = -1;
    for (int n = 0; n < TILEX * TILEY; n++) {
        f.tiles[(size_t)n * 4] = 36; /* the sky */
    }
    const int without = shadow();
    carries(1);
    CHECK(shadow() < without / 2); /* what it would be */
    carries((float)LAMP_BY_DAY);
    CHECK(shadow() > without * 3 / 4);

    for (int x = 20; x <= 36; x++) { /* its shade is a good two tiles wide */
        f.wall(x, 26);
    }
    const int lit = f.ground(f.picture(), 28.5f, 27.9f), beyond = f.ground(f.picture(), 28.5f, 31.5f);
    carries(1);
    CHECK(std::abs(lit - f.ground(f.picture(), 28.5f, 27.9f)) <= 2);
    f.lamps.clear();
    CHECK(lit > f.ground(f.picture(), 28.5f, 27.9f) * 3 / 2);
    CHECK(std::abs(beyond - f.ground(f.picture(), 28.5f, 31.5f)) <= 4);
}

TEST_CASE("picture: by day a lit room hardly shines out, by its window or its door, and is as bright inside")
{
    LitField f;
    const auto at_day_and_night = [&] {
        f.sun = 0;
        Frame night = f.picture();
        f.sun = 55;
        return std::pair(f.picture(), std::move(night));
    };

    for (int n = 0; n < TILEX * TILEY; n++) {
        f.tiles[(size_t)n * 4 + 2] = 0; /* so thick are the clouds: the lamp's light is all there is */
    }
    for (int x = 20; x <= 36; x++) {
        f.wall(x, 28);
        for (int y = 29; y < 36; y++) {
            f.tiles[(size_t)(x + y * TILEX) * 4 + 3] = TILE_ROOF;
        }
    }
    f.lamps = {{28.5f, 31.5f, 1.8f, 120, 0xFFFFFF}};
    const int dark = f.ground(f.picture(), 28.5f, 26.5f);
    for (const bool window : {true, false}) {
        CAPTURE(window);
        f.tiles[(size_t)(28 + 28 * TILEX) * 4 + 3] = window ? TILE_WINDOW | TILE_HOLE : 0;
        if (!window) {
            f.tiles[(size_t)(28 + 28 * TILEX) * 4 + 1] = 0;
        }
        const auto [day, night] = at_day_and_night();

        CHECK(f.ground(night, 28.5f, 26.5f) > dark + 20);
        CHECK(f.ground(day, 28.5f, 26.5f) - dark < (f.ground(night, 28.5f, 26.5f) - dark) / 2);
        CHECK(f.ground(day, 28.5f, 30.5f) == f.ground(night, 28.5f, 30.5f));
    }
}

TEST_CASE("picture: a painted arch seen from inside is dark at night and bright when the sun shines through it")
{
    LitField f;
    auto arch = [&](int in_the_wall) { /* the room is on the viewer's side of the wall */
                                       for (int x = 20; x <= 36; x++) {
                                           f.wall(x, 28);
                                           for (int y = 20; y < 28; y++) {
                                               f.tiles[(size_t)(x + y * TILEX) * 4 + 3] = TILE_ROOF;
                                           }
                                       }
                                       for (const int x : {27, 28}) {
                                           f.tiles[(size_t)(x + 28 * TILEX) * 4 + 3] = (unsigned char)in_the_wall;
                                       }
                                       const Frame p = f.picture({}, [&](Renderer &r) {
                                           WorldSprite w = {BLOCK, FX_LIGHTED};

                                           w.block = 44;
                                           r.sprite(w, f.w.foot());
                                       });
                                       return p;
    };

    f.lamps = {{27.9f, 24.5f, 1.8f, 250, 0xFFFFFF}}; /* its light falls out, and does not come back in */
    /* a pixel of the hole, of the sill and of the wall below: the window stands out from the wall */
    const int x = f.w.mid.x - 13, hole = f.w.mid.y - 39, sill = hole + 12, below = hole + 28;
    const Frame shut = arch(0), night = arch(TILE_WINDOW);

    CHECK(night.bright(x, hole) < shut.bright(x, hole) * 9 / 10);
    CHECK(night.bright(x, sill) < shut.bright(x, sill) * 9 / 10);
    CHECK(std::abs(night.bright(x, below) - shut.bright(x, below)) <= 12);
    f.lamps.clear();
    f.sun = 64, f.sun_x = 0, f.sun_y = 1, f.slope = 0.7f;
    const Frame floor = arch(TILE_WINDOW);
    CHECK(floor.bright(x, hole) > arch(0).bright(x, hole) * 3 / 2);
    CHECK(floor.bright(x, sill) < floor.bright(x, hole) * 9 / 10);
    /* and lies on the floor as wide as the arch: 1.2 of height at a slope of 0.7 is a little over a tile and a half */
    CHECK(f.ground(floor, 27.9f, 26.7f) > f.ground(floor, 26.9f, 26.7f) * 3 / 2);
    CHECK(f.ground(floor, 27.9f, 26.7f) > f.ground(floor, 28.9f, 26.7f) * 3 / 2);
}

TEST_CASE("picture: the side of a wall that looks to the lamp is the bright one")
{
    LitField f;
    auto sides = [&](float x, float y) {
        f.lamps = {{x, y, 1.5f, 200, 0xFFFFFF}};
        const Frame p = f.picture({}, [&](Renderer &r) {
            WorldSprite wall = {BLOCK, FX_LIGHTED};

            wall.block = 44;
            r.sprite(wall, f.w.foot());
        });
        return std::pair(p.bright(f.w.mid.x - 8, f.w.mid.y - 25), p.bright(f.w.mid.x + 8, f.w.mid.y - 25));
    };

    f.wall(28, 28);
    const auto [left, right] = sides(28.5f, 26);
    CHECK(left > right * 3 / 2);
    const auto [left2, right2] = sides(31, 28.5f);
    CHECK(right2 > left2 * 3 / 2);
}

TEST_CASE(
        "picture: the side of a wall that looks into a room nobody sees has no light, of the sun or of a lamp outside")
{
    for (const bool by_sun : {false, true}) {
        LitField f;
        const auto side = [&] {
            const Frame p = f.picture({}, [&](Renderer &r) {
                WorldSprite wall = {BLOCK, FX_LIGHTED};

                wall.block = 44;
                r.sprite(wall, f.w.foot());
            });
            return p.bright(f.w.mid.x - 8, f.w.mid.y - 25);
        };

        INFO("the sun: ", by_sun);
        f.wall(28, 28);
        const int none = side();
        if (by_sun) {
            f.sun = 60, f.sun_x = 0, f.sun_y = -1;
        } else {
            f.lamps = {{28.5f, 22.5f, 5, 200, 0xFFFFFF}};
        }
        CHECK(side() > none + 20); /* open ground before it */
        for (int y = 24; y <= 27; y++) {
            for (int x = 25; x <= 31; x++) {
                f.wall(x, y);
                f.tiles[(size_t)(x + y * TILEX) * 4 + 3] = TILE_ROOF | TILE_HIDDEN;
            }
        }
        CHECK(side() == none);
    }
}

TEST_CASE("picture: the light from everywhere goes over smoothly between the hidden tiles of a room")
{
    LitField f;

    for (int y = 20; y <= 36; y++) {
        for (int x = 20; x <= 36; x++) {
            const size_t n = (size_t)(x + y * TILEX) * 4;

            f.wall(x, y);
            f.tiles[n] = x < 28 ? 0 : 128;
            f.tiles[n + 3] = TILE_ROOF | TILE_HIDDEN;
        }
    }
    const Frame p = f.picture();
    const int dark = f.ground(p, 27.1f, 28.5f), edge = f.ground(p, 27.9f, 28.5f), bright = f.ground(p, 28.9f, 28.5f);

    CHECK(edge > dark + 10);
    CHECK(bright > edge + 10);
}

TEST_CASE("picture: a light somebody has on himself does not light him, but others")
{
    LitField f;
    auto lit = [&](unsigned own) {
        const Frame p = f.picture(
                {}, [&](Renderer &r) { r.sprite({PERSON, FX_LIGHTED | own << FX_OWN_LIGHT_AT}, f.w.foot()); });
        return p.bright(f.w.mid.x, f.w.mid.y - 30);
    };

    f.still = 0;
    const int dark = lit(0);
    f.lamps = {{28.5f, 28.5f, 1, 60, 0xFF4040}};
    CHECK(lit(0) > dark * 3 / 2);
    CHECK(std::abs(lit(1) - dark) <= 6);
}

TEST_CASE("picture: a light somebody has on himself does not light his image in a mirror either")
{
    LitField f;
    static constexpr SpriteMirror::Column columns[] = {{14, 0, 40}, {15, 0, 40}, {16, 0, 40}, {17, 0, 40}};
    const Glass glass = {PLAIN, columns};
    const Foot foot = f.w.foot();
    auto image = [&](unsigned own) {
        const Frame p = f.picture({}, [&](Renderer &r) {
            r.sprite({PERSON, 0}, foot); /* an image lets a little of what is behind it through: here nothing lit */
            r.mirror({PERSON, FX_LIGHTED | own << FX_OWN_LIGHT_AT}, foot, glass, foot, foot);
        });
        return p.bright(f.w.mid.x - 1, f.w.mid.y - 30);
    };

    f.still = 0;
    for (int n = 0; n < TILEX * TILEY; n++) {
        f.tiles[(size_t)n * 4] = 60;
    }
    const int dark = image(0);
    f.lamps = {{28.5f, 28.5f, 1, 60, 0xFF4040}};
    CHECK(image(0) > dark * 5 / 4);
    CHECK(std::abs(image(1) - dark) <= 6);
}

TEST_CASE("picture: who is seen in a mirror is seen in its glass only, exchanged left and right")
{
    LitField f;
    static constexpr SpriteMirror::Column columns[] = {{14, 10, 20}, {15, 8, 22}, {16, 10, 20}, {17, 12, 18}};
    const Glass glass = {PLAIN, columns};
    const Foot foot = f.w.foot();

    for (int n = 0; n < TILEX * TILEY; n++) {
        f.tiles[(size_t)n * 4] = 255;
    }
    auto seen = [&](int right) {
        return f.picture({}, [&](Renderer &r) {
            r.mirror({QUARTERS, FX_LIGHTED}, {foot.x + right, foot.y}, glass, foot, foot);
        });
    };
    const Frame none = f.picture(), p = seen(0);
    const Box b = difference(none, p);
    const int x = f.w.mid.x - 16 + 14, y = f.w.mid.y - 32;

    CHECK(b.inside(x, y + 8, 4, 15));
    CHECK(b.count <= 11 + 15 + 11 + 7);
    CHECK(b.count >= 24); /* (the picture has a hole in one quarter) */
    CHECK(p.at(x + 3, y + 11) == none.at(x + 3, y + 11));
    auto green = [&](const Frame &q) {
        const color_t c = q.at(x + 1, y + 12);
        return (int)(c >> 8 & 255) - (int)(c >> 16 & 255);
    };
    CHECK(green(seen(6)) > 40); /* the left side of the glass shows the right half of him, which is green */
    CHECK(green(seen(-8)) < 0);
    CHECK(difference(none, seen(60)).count == 0);
}

TEST_CASE("screen: F10's brightness goes for the weather and the spells too")
{
    World w;
    static unsigned char none[TILEX * TILEY], much[TILEX * TILEY];
    auto sum = [&](const std::function<void(Renderer &)> &draw) {
        double all = 0;
        platform->now = 1000;
        const Frame p = shot(draw);
        for (int y = w.mid.y - 60; y < w.mid.y + 10; y++) {
            for (int x = w.mid.x - 25; x < w.mid.x + 25; x++) {
                all += p.bright(x, y);
            }
        }
        return all;
    };
    auto fog = [&](Renderer &r) {
        r.weather(Weather::Fog, {much, none, none}, w.foot(0, 0));
    };
    auto spell = [&](Renderer &r) {
        r.spell(SPELL_VISUAL_LIGHT, 200, true, w.foot(), 0);
    };

    std::fill(std::begin(much), std::end(much), (unsigned char)120);
    const double dim_fog = sum(fog), dim_spell = sum(spell);
    for (int n = 0; n < 4; n++) {
        screen->cycle_gamma();
    }
    const double bright_fog = sum(fog), bright_spell = sum(spell);
    screen->cycle_gamma();
    REQUIRE(dim_fog > 10000);
    REQUIRE(dim_spell > 1000);
    CHECK(bright_fog > dim_fog * 1.15);
    CHECK(bright_spell > dim_spell * 1.1);
    CHECK(sum(fog) == dim_fog);
}

TEST_CASE("minimap: the player's tile in the middle, the others as the world lies, black off the map")
{
    static color_t map[1024 * 1024];
    std::fill(std::begin(map), std::end(map), (color_t)0x404040);
    map[2 + 2 * 1024] = COL_RED;   /* x 2, y 2: the player */
    map[2 + 3 * 1024] = COL_GREEN; /* a tile further along x: right and down */
    auto drawn = [&](unsigned int version, int x, int y, int size = 128) {
        return shot([&](Renderer &r) { r.minimap({map, version, x, y, 8}, 100, 100, size, size); });
    };
    const Frame p = drawn(1, 2, 2);

    CHECK(p.at(164, 164) == COL_RED);
    CHECK(p.at(172, 168) == COL_GREEN);
    CHECK(p.at(180, 160) == 0x404040);
    CHECK(p.at(101, 164) == 0); /* west of the map's edge */
    CHECK(p.at(99, 164) == 0);

    /* the picture is kept, but never longer than it is right */
    CHECK(difference(p, drawn(1, 2, 2)).count == 0);
    map[2 + 2 * 1024] = COL_BLUE;
    CHECK(drawn(2, 2, 2).at(164, 164) == COL_BLUE);
    CHECK(drawn(2, 3, 2).at(164, 164) == COL_GREEN); /* the player has walked */
    CHECK(drawn(2, 3, 2, 64).at(132, 132) == COL_GREEN);
    CHECK(drawn(2, 3, 2, 64).at(170, 132) == 0);
    map[2 + 3 * 1024] = COL_RED;
    CHECK(drawn(0, 3, 2, 64).at(132, 132) == COL_RED); /* (0: nobody says whether it has changed) */
}

TEST_CASE("weather: its picture is kept until the layer has changed")
{
    World w;
    static unsigned char none[TILEX * TILEY], much[TILEX * TILEY];
    auto fog = [&](unsigned int version) {
        platform->now = 1000;
        return shot([&](Renderer &r) {
            r.fillrect(0, 0, 1024, 768, 0x506070);
            r.weather(Weather::Fog, {much, none, none, version}, w.foot(0, 0));
        });
    };

    std::fill(std::begin(much), std::end(much), (unsigned char)0);
    const Frame clear = fog(1);
    CHECK(clear.at(w.mid.x, w.mid.y) == 0x506070);
    std::fill(std::begin(much), std::end(much), (unsigned char)200);
    const Frame thick = fog(2);
    CHECK(thick.bright(w.mid.x, w.mid.y) > clear.bright(w.mid.x, w.mid.y) + 50);
    CHECK(difference(thick, fog(2)).count == 0);
}

TEST_CASE("screen: the canvas takes a new size, F10 goes round the brightness, F9 writes the picture")
{
    auto square = [](Renderer &r) {
        r.icon(PLAIN, 0, 0);
    };

    REQUIRE(screen->resize(1024, 768, 1) == 0);
    CHECK(screen->width() == 1024);
    Frame p = shot([](Renderer &r) { r.fillrect(1023, 767, 1, 1, COL_RED); });
    CHECK(p.at(1023, 767) == COL_RED);
    screen->resize(W, H, 0);

    int before = shot(square).bright(5, 5);
    const int normal = before;
    for (float step : {1.05f, 1.1f, 1.15f, 1.2f}) {
        CHECK(screen->cycle_gamma() == doctest::Approx(step));
        const int now = shot(square).bright(5, 5);
        CHECK(now > before);
        before = now;
    }
    CHECK(screen->cycle_gamma() == doctest::Approx(1.0f));
    CHECK(shot(square).bright(5, 5) == normal);

    fs::remove("screenshot.png");
    screen->savescreen();
    shot(square);
    SDL_Surface *s = SDL_LoadPNG("screenshot.png");
    REQUIRE(s);
    CHECK(s->w == W);
    Uint8 r, g, b, a;
    CHECK(SDL_ReadSurfacePixel(s, 5, 5, &r, &g, &b, &a));
    CHECK(rgb(r, g, b) == GREY);
    SDL_DestroySurface(s);
    fs::remove("screenshot.png"); /* once: not every frame from then on */
    shot(square);
    CHECK_FALSE(fs::exists("screenshot.png"));
}

/* ---- the platform ---- */

namespace {

void send(SDL_Event e)
{
    e.common.timestamp = 0;
    REQUIRE(SDL_PushEvent(&e));
    while (platform->pump_events()) {
    }
}
void press(SDL_Keycode code, SDL_Scancode scan = SDL_SCANCODE_UNKNOWN, SDL_Keymod mod = SDL_KMOD_NONE)
{
    SDL_Event e = {};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = code;
    e.key.scancode = scan;
    e.key.mod = mod;
    send(e);
}
void typed(const char *text)
{
    SDL_Event e = {};
    e.type = SDL_EVENT_TEXT_INPUT;
    e.text.text = text;
    send(e);
}

} // namespace

TEST_CASE("platform: keys and letters of the window reach the chat line, others than plain ones are left out")
{
    World w;
    Chat &chat = client().chat;

    chat = Chat{};
    press(SDLK_RETURN);
    CHECK(chat.chat_open);
    typed("hi \xc3\xa4!");
    CHECK(std::string(chat.input, (size_t)chat.in_len) == "hi !");
    press(SDLK_BACKSPACE);
    press(SDLK_LEFT);
    CHECK(chat.cur_pos == 2);
    press(SDLK_KP_4, SDL_SCANCODE_KP_4); /* without Num Lock the number pad moves */
    CHECK(chat.cur_pos == 1);
    press(SDLK_END);
    CHECK(chat.cur_pos == 3);
    chat = Chat{};
}

TEST_CASE("platform: a click on a window of another size lands on the same place of the canvas")
{
    World w; /* the canvas is 1024 x 768 */
    InputState &in = client().input;
    int ww, wh, x, y, pw, ph;

    in = InputState{};
    platform->window_pixels(&ww, &wh);
    platform->present_rect(&x, &y, &pw, &ph);
    auto move = [&](float px, float py) {
        SDL_Event e = {};
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.x = px;
        e.motion.y = py;
        send(e);
    };
    move((float)x + (float)pw / 2.0f, (float)y + (float)ph / 2.0f);
    CHECK(std::abs(in.mx - 512) <= 1);
    CHECK(std::abs(in.my - 384) <= 1);
    move(-50.0f, 100000.0f); /* outside: the nearest edge */
    CHECK(in.mx == 0);
    CHECK(in.my == 767);
}

/* no test: SHOW_SPELL=KIND SHOW_OUT=FILE.png SHOW_GAME=FOLDER (show_spell.sh) draws that spell with the game's own
   graphics on a character, at eight ages from left to right, twice as large */
TEST_CASE("pipelines: any way to draw can be had, and is made once")
{
    SDL_GPUDevice *const device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, nullptr);
    GpuPipelines p;

    REQUIRE(device);
    REQUIRE(p.load_shaders(device));
    REQUIRE(p.make_usual());
    CHECK(p.light());
    CHECK(p.late() == 0);
    for (int program = 0; program < PROGRAMS; program++) {
        for (int blend = 0; blend < BLENDS; blend++) {
            for (bool with_stands : {false, true}) {
                CAPTURE(program);
                CAPTURE(blend);
                SDL_GPUGraphicsPipeline *const one = p.get((Program)program, (Blend)blend, with_stands);

                CHECK(one);
                CHECK(p.get((Program)program, (Blend)blend, with_stands) == one);
            }
        }
    }
    CHECK(p.late() > 0);
    CHECK(p.late() < PROGRAMS * BLENDS * 2);
    p.close();
    SDL_DestroyGPUDevice(device);
}

/* the start makes the pipelines the game draws with: a new one takes some drivers half a second, in the middle of the
   game. (The last test, so that all the pictures above count too.) */
TEST_CASE("pipelines: nothing the game draws has to wait for one")
{
    LitField f;
    static unsigned char much[TILEX * TILEY], none[TILEX * TILEY];
    const WeatherGrid grid = {much, none, none};
    const Foot person = f.w.foot(28, 27);

    std::fill(std::begin(much), std::end(much), (unsigned char)255);
    f.wall(28, 28);
    f.lamps = {{28.5f, 24.5f, 2.2f, 200, 0xFFFFFF}};
    for (Weather over : {Weather::Fog, Weather::Rain}) {
        f.picture([&](Renderer &r) { r.shadow({SHORT}, person, 0); },
                  [&](Renderer &r) {
                      for (Weather on_ground : {Weather::Puddles, Weather::SnowGround, Weather::RainRings}) {
                          r.weather(on_ground, grid, f.w.foot(0, 0));
                      }
                      r.sprite({SHORT, FX_LIGHTED}, person);
                      r.shadow_on_wall({SHORT}, person, 0, 28, 28, false, 44);
                      for (int kind : {SPELL_VISUAL_PROTECT, SPELL_VISUAL_BLAST, SPELL_VISUAL_CURSE}) {
                          r.spell(kind, 40, true, person, PERSON);
                      }
                      r.weather(over, grid, f.w.foot(0, 0));
                      r.spell(SPELL_VISUAL_BLAST, 40, true, person, PERSON);
                  });
    }
    CHECK(screen->late_pipelines() == 0);
}

TEST_CASE("show a spell" * doctest::skip())
{
    constexpr int FLOOR = 1002, SOMEBODY = 5072, AGES = 8;
    static cmap tiles[TILEX * TILEY];
    const int kind = atoi(getenv("SHOW_SPELL"));

    std::string err;

    REQUIRE_MESSAGE(app().sprites.load(std::string(getenv("SHOW_GAME")) + "/sprites", err), err);
    client().layout = Layout{};
    layout_modern(1920, 1080);
    client().world.map = tiles;
    screen->resize(1920, 1080, 1);
    const Frame p = shot([&](Renderer &r) {
        for (int n = 0; n < AGES; n++) {
            /* (x + 1, y + 1) is 32 pixels to the right */
            const int at = TILEX / 2 - AGES * 3 / 2 + n * 3 + 1, age16 = (n * 36 / AGES + 2) * 16;
            auto foot = [&](int dx, int dy) {
                const ui_point at_foot = iso_foot(client().layout, at + dx, at + dy, WORLD_XOFF, 0);
                return Foot{at_foot.x, at_foot.y};
            };

            for (int dy = 1; dy >= -1; dy--) {
                for (int dx = -1; dx <= 1; dx++) {
                    r.floor(FLOOR, 0, foot(dx, dy));
                }
            }
            r.spell(kind, age16, false, foot(0, 0), SOMEBODY);
            r.sprite({SOMEBODY}, foot(0, 0));
            r.spell(kind, age16, true, foot(0, 0), SOMEBODY);
        }
    });
    const ui_point mid = iso_foot(client().layout, TILEX / 2, TILEY / 2, WORLD_XOFF, 0);
    const SDL_Rect part = {mid.x - 420, mid.y - 130, 840, 160};
    SDL_Surface *all = SDL_CreateSurfaceFrom(p.w, p.h, SDL_PIXELFORMAT_RGB24, (void *)p.rgb.data(), p.w * 3);
    SDL_Surface *row = SDL_CreateSurface(part.w * 2, part.h * 2, SDL_PIXELFORMAT_RGB24);

    CHECK(SDL_BlitSurfaceScaled(all, &part, row, NULL, SDL_SCALEMODE_NEAREST));
    CHECK(SDL_SavePNG(row, getenv("SHOW_OUT")));
    SDL_DestroySurface(row);
    SDL_DestroySurface(all);
    client().world.map = nullptr;
}

int main(int argc, char **argv)
{
    doctest::Context context(argc, argv);
    char folder[] = "/tmp/merc-client-picture-XXXXXX", buf[2048];
    const fs::path old = fs::current_path();

    if (!SDL_Init(SDL_INIT_VIDEO) || !mkdtemp(folder)) {
        fprintf(stderr, "picture tests: %s\n", SDL_GetError());
        return 1;
    }
    fs::current_path(folder);
    write_pictures();
    if (!read_sprites()) {
        return 1;
    }
    int result = 1;
    {
        TestPlatform the_platform;
        GpuRenderer the_screen;

        platform = &the_platform;
        screen = &the_screen;
        app().platform = platform;
        app().renderer = screen;
        app().init_done = 1;
        platform->window_create();
        if (const int code = screen->init(W, H)) {
            screen->init_failure_text(code, buf, sizeof buf);
            fprintf(stderr, "picture tests: %s\n", buf);
        } else {
            if (getenv("SHOW_SPELL")) {
                context.addFilter("test-case", "show a spell");
                context.setOption("no-skip", true);
            }
            result = context.run();
            screen->deinit();
        }
    }
    fs::current_path(old);
    fs::remove_all(folder);
    SDL_Quit();
    return result;
}
