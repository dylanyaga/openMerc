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
 * The tiles' animation (game/tile_animation.cpp): which picture a character
 * or an item shows from tick to tick, and where a walking character is between
 * two tiles.
 */
#include "doctest.h"
#include "interface_doubles.h"
#include "known_sprites.h"

#include "Common/speed_table.h"
#include "game/world_copy.h"

namespace {

constexpr int SPRITE = 2000;

/* a character of the fastest speed (a step at every tick) with this status; every tick shows one picture */
struct Actor {
    cmap t = {};
    explicit Actor(int status, int sprite = SPRITE)
    {
        client().chat = Chat{};
        client().world.ctick = 0;
        t.ch_status = (unsigned char)status;
        t.ch_sprite = (unsigned short)sprite;
    }
    /* the picture of this tick, counted from the sprite */
    int tick()
    {
        const int picture = animate_char(t) - t.ch_sprite;

        client().world.ctick = (client().world.ctick + 1) % 20;
        return picture;
    }
    std::vector<int> ticks(int n)
    {
        std::vector<int> all;

        while (n-- > 0) {
            all.push_back(tick());
        }
        return all;
    }
};

using Pictures = std::vector<int>;

} // namespace

TEST_CASE("animation: standing shows the direction's own picture")
{
    for (int dir = 0; dir < 8; dir++) {
        Actor a(dir);

        CHECK(a.ticks(3) == Pictures{8 * dir, 8 * dir, 8 * dir});
        CHECK(a.t.ch_status == dir);
        CHECK(a.t.obj_xoff == 0);
        CHECK(a.t.obj_yoff == 0);
    }
}

TEST_CASE("animation: a character with pictures for standing runs through its eight, any other shows its one")
{
    KnownSprites sprites;

    sprites.add(SPRITE, "characters/templar/stand/up").file("characters/templar/stand/left");
    sprites.add(4048, "characters/flame/stand/up.1");
    for (int i = 1; i <= 8; i++) {
        sprites.file("characters/flame/stand/left." + std::to_string(i));
    }
    sprites.read();
    Actor a(2, 4048), other(2);

    CHECK(a.ticks(9) == Pictures{17, 18, 19, 20, 21, 22, 23, 16, 17});
    CHECK(other.ticks(9) == Pictures(9, 16));
}

TEST_CASE("animation: walking straight shows eight pictures and starts over")
{
    Actor a(16);

    CHECK(a.ticks(9) == Pictures{64, 65, 66, 67, 68, 69, 70, 71, 64});
    CHECK(a.t.ch_status == 17);
}

TEST_CASE("animation: walking slantwise takes twelve steps for the same number of pictures")
{
    Actor a(84);

    CHECK(a.ticks(13) == Pictures{120, 120, 121, 122, 122, 123, 124, 124, 125, 126, 126, 127, 120});
}

TEST_CASE("animation: a walking character gets from his tile towards the next one, in each of the eight directions")
{
    /* the status a direction starts at, its steps, and the next tile's place on the screen: half a tile's width is 16
       across and 8 down, a whole one 32 and 16 */
    const struct {
        int first, steps, x, y;
    } ways[] = {{16, 8, -16, 8},  {24, 8, 16, -8},  {32, 8, -16, -8}, {40, 8, 16, 8},
                {48, 12, -32, 0}, {60, 12, 0, -16}, {72, 12, 0, 16},  {84, 12, 32, 0}};

    for (const auto &w : ways) {
        Actor a(w.first);
        int at = 0;

        a.tick();
        CHECK(a.t.obj_xoff == 0);
        CHECK(a.t.obj_yoff == 0);
        for (int n = 1; n < w.steps; n++) {
            a.tick();
            /* always on the line to the next tile, further every time (whole pixels: one less is rounding) */
            CHECK(std::abs(a.t.obj_xoff - w.x * n / w.steps) <= 1);
            CHECK(std::abs(a.t.obj_yoff - w.y * n / w.steps) <= 1);
            const int now = std::abs(a.t.obj_xoff) + std::abs(a.t.obj_yoff);
            CHECK(now > at);
            at = now;
        }
    }
}

TEST_CASE("animation: turning shows four pictures in place, whatever came before it")
{
    for (int n = 0; n < 16; n++) {
        Actor a(96 + 4 * n);

        a.t.obj_xoff = a.t.obj_yoff = 9; /* from a walk */
        CHECK(a.ticks(5) == Pictures{128 + 4 * n, 129 + 4 * n, 130 + 4 * n, 131 + 4 * n, 128 + 4 * n});
        Actor last(96 + 4 * n + 3);
        last.t.obj_xoff = 9;
        last.tick();
        CHECK(last.t.obj_xoff == 0);
    }
}

TEST_CASE("animation: an action's pictures depend on the action")
{
    const struct {
        int action, group;
    } actions[] = {{0, 0}, {1, 1}, {3, 6}, {5, 2}, {9, 7}, {10, 4}};

    for (const auto &a : actions) {
        Actor actor(168); /* facing down */

        actor.t.ch_stat_off = (unsigned char)a.action;
        CHECK(actor.tick() == 200 + 32 * a.group);
        CHECK(actor.tick() == 201 + 32 * a.group);
    }
}

TEST_CASE("animation: a stunned character stays at his step, a slow one takes it on some ticks only")
{
    Actor stunned(18);

    stunned.t.flags = STUNNED;
    CHECK(stunned.ticks(3) == Pictures{66, 66, 66});
    CHECK(stunned.t.obj_xoff == -(32 * 2 / 8) / 2);

    Actor slow(16);
    slow.t.ch_speed = 19; /* one step in twenty ticks */
    slow.ticks(20);
    CHECK(slow.t.ch_status == 17);
}

TEST_CASE("animation: every status the server sends has a motion, any other is said and drawn as the bare sprite")
{
    for (int status = 0; status < 256; status++) {
        Actor a(status);
        const int picture = a.tick();
        const bool known = status < 8 || (status >= 16 && status < 192);

        CHECK((picture != 0 || status == 0) == known);
        CHECK((client().chat.logtext[0][0] == 0) == known);
    }
}

TEST_CASE("animation: the items' pictures are the row of their sprite, whatever its numbers are")
{
    KnownSprites sprites;

    /* 100 to 107 one after the other, but a lamp whose low pictures lie between its own */
    for (int i = 0; i < 8; i++) {
        sprites.add(100 + i, "effects/rising." + std::to_string(i + 1));
    }
    for (int i = 0; i < 4; i++) {
        sprites.add(200 + 2 * i, "things/lamp." + std::to_string(i + 1));
        sprites.add(201 + 2 * i, "things/lamp.low." + std::to_string(i + 1));
    }
    sprites.add(300, "things/portal.1").add(299, "things/portal.2").add(301, "things/stone");
    for (int i = 0; i < 64; i++) {
        sprites.add(400 + i, "things/flames." + std::to_string(i + 1));
    }
    sprites.read();
    auto pictures = [](int status, int n, int sprite = 100) {
        cmap t = {};
        Pictures all;

        t.it_status = (unsigned char)status;
        t.it_sprite = (unsigned short)sprite;
        for (int tick = 0; tick < 20 && n > 0; tick++) {
            client().world.ctick = tick;
            if (speed_step(10, tick)) { /* it changes on every other tick */
                all.push_back(animate_item(t) - sprite);
                n--;
            } else {
                const int before = t.it_status;
                animate_item(t);
                CHECK(t.it_status == before);
            }
        }
        return all;
    };

    CHECK(pictures(0, 3) == Pictures{0, 0, 0});
    CHECK(pictures(1, 3) == Pictures{0, 0, 0});
    CHECK(pictures(2, 5) == Pictures{0, 1, 2, 3, 0});
    CHECK(pictures(2, 5, 200) == Pictures{0, 2, 4, 6, 0});
    CHECK(pictures(6, 3) == Pictures{0, 1, 0});
    CHECK(pictures(8, 9) == Pictures{0, 1, 2, 3, 4, 5, 6, 7, 0});
    CHECK(pictures(19, 3) == Pictures{3, 4, 0}); /* five pictures, begun in the middle */
    CHECK(pictures(6, 3, 300) == Pictures{0, -1, 0});
    CHECK(pictures(8, 3, 300) == Pictures{0, -1, -1}); /* it has no more: never the picture of another thing */
    CHECK(pictures(8, 3, 301) == Pictures{0, 0, 0});

    cmap t = {};
    t.it_status = 21;
    t.it_sprite = 400;
    client().world.ticker = 64 + 5; /* 64 pictures by the clock */
    CHECK(animate_item(t) == 405);
    client().chat = Chat{};
    t.it_status = 22;
    CHECK(animate_item(t) == 400);
    CHECK(std::string(client().chat.logtext[0]) == "Unknown it_status");
}

TEST_CASE("animation: a tile shows its floor, its item and its character, and nothing left from the tick before")
{
    static cmap tiles[TILEX * TILEY];
    KnownSprites sprites;

    sprites.add(100, "things/door.1").add(101, "things/door.2").read();
    fresh_world();
    client().world.map = tiles;
    for (cmap &t : tiles) {
        t = cmap{};
        t.obj1 = t.obj2 = t.ovl_xoff = t.ovl_yoff = 5;
    }
    tiles[0].ba_sprite = 1000;
    tiles[1].it_sprite = 100;
    tiles[1].it_status = 7;
    tiles[2].ch_sprite = SPRITE;
    tiles[2].ch_status = 3;
    client().world.map.tick();
    CHECK(tiles[0].back == 1000);
    CHECK(tiles[0].obj1 == 0);
    CHECK(tiles[0].obj2 == 0);
    CHECK(tiles[0].ovl_xoff == 0);
    CHECK(tiles[0].ovl_yoff == 0);
    CHECK(tiles[1].obj1 == 101);
    CHECK(tiles[2].obj2 == SPRITE + 24);
    client().world.map = nullptr;
}
