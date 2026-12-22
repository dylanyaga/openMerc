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
 * Smooth movement between ticks (game/interp.cpp): the camera and the characters move (1 - f) of what they
 * moved in the last tick back, a character keeps its place across a tile border, a jump is not glided, and
 * what belongs to no character moves with the camera only.
 */
#include "doctest.h"
#include "interface_doubles.h"

#include "game/draw_list.h"
#include "game/interp.h"
#include "game/world_copy.h"

namespace {

cmap *map(void)
{
    static cmap tiles[TILEX * TILEY];

    client().world = WorldCopy{};
    client().world.map = tiles;
    memset(tiles, 0, sizeof(tiles));
    for (int n = 0; n < TILEX * TILEY; n++) {
        tiles[n].x = (unsigned short)(100 + n % MAPX);
        tiles[n].y = (unsigned short)(200 + n / MAPX);
    }
    return tiles;
}

const int CENTER = (TILEX / 2) + (TILEY / 2) * MAPX;

void shift_of(const Interp &in, int ch, float f, int *dx, int *dy)
{
    in.shift(ch, f, dx, dy);
}

} // namespace

TEST_CASE("interp: nothing moved, nothing shifts")
{
    Interp in;
    cmap *t = map();
    int dx, dy;

    t[CENTER + 3].ch_nr = 7;
    t[CENTER + 3].ch_sprite = 100;
    in.advance(client().world.map);
    in.advance(client().world.map);
    shift_of(in, 7, 0.0f, &dx, &dy);
    CHECK(dx == 0);
    CHECK(dy == 0);
    shift_of(in, 0, 0.0f, &dx, &dy);
    CHECK(dx == 0);
    CHECK(dy == 0);
}

TEST_CASE("interp: a walking character gains offset over the tick, the camera standing still")
{
    Interp in;
    cmap *t = map();
    int dx, dy;

    t[CENTER + 3].ch_nr = 7;
    t[CENTER + 3].ch_sprite = 100;
    in.advance(client().world.map);
    t[CENTER + 3].obj_xoff = 8; /* walked 8 pixels right and 4 down this tick */
    t[CENTER + 3].obj_yoff = 4;
    in.advance(client().world.map);

    shift_of(in, 7, 0.0f, &dx, &dy); /* the start of the tick: back where it was */
    CHECK(dx == -8);
    CHECK(dy == -4);
    shift_of(in, 7, 0.5f, &dx, &dy);
    CHECK(dx == -4);
    CHECK(dy == -2);
    shift_of(in, 7, 1.0f, &dx, &dy); /* the end: where the tick left it */
    CHECK(dx == 0);
    CHECK(dy == 0);
    shift_of(in, 0, 0.0f, &dx, &dy); /* the tile's own things do not move */
    CHECK(dx == 0);
    CHECK(dy == 0);
}

TEST_CASE("interp: the camera follows the player, everything else is carried by it")
{
    Interp in;
    cmap *t = map();
    int dx, dy;

    t[CENTER].ch_nr = 1; /* the player */
    t[CENTER].ch_sprite = 100;
    in.advance(client().world.map);
    t[CENTER].obj_xoff = 6;
    t[CENTER].obj_yoff = 3;
    in.advance(client().world.map);

    shift_of(in, 0, 0.0f, &dx, &dy); /* the world is 6, 3 behind: the camera has not got there */
    CHECK(dx == 6);
    CHECK(dy == 3);
    shift_of(in, 1, 0.0f, &dx, &dy); /* the player moved with the camera: stays in place on the screen */
    CHECK(dx == 0);
    CHECK(dy == 0);
    shift_of(in, 0, 0.5f, &dx, &dy);
    CHECK(dx == 3);
    CHECK(dy == 2); /* 1.5, rounded */
}

TEST_CASE("interp: a character stepping onto the next tile glides across the border")
{
    Interp in;
    cmap *t = map();
    int dx, dy;

    t[CENTER + 1].ch_nr = 9; /* standing 28 pixels into its step, on the tile it leaves */
    t[CENTER + 1].ch_sprite = 100;
    t[CENTER + 1].obj_xoff = 14;
    t[CENTER + 1].obj_yoff = 7;
    in.advance(client().world.map);
    t[CENTER + 1].ch_nr = 0; /* next tick: on the next tile (x + 1: 16 right, 8 down), offset 0 */
    t[CENTER + 1].ch_sprite = 0;
    t[CENTER + 1].obj_xoff = t[CENTER + 1].obj_yoff = 0;
    t[CENTER + 2].ch_nr = 9;
    t[CENTER + 2].ch_sprite = 100;
    in.advance(client().world.map);

    /* before: 16 * (101 + 200) + 14, after 16 * (102 + 200): 2 pixels further right, 1 down */
    shift_of(in, 9, 0.0f, &dx, &dy);
    CHECK(dx == -2);
    CHECK(dy == -1);
}

TEST_CASE("interp: a jump (a teleport) is not glided; a new character appears in place")
{
    Interp in;
    cmap *t = map();
    int dx, dy;

    t[CENTER + 1].ch_nr = 3;
    t[CENTER + 1].ch_sprite = 100;
    in.advance(client().world.map);
    t[CENTER + 1].ch_nr = 0;
    t[CENTER + 1].ch_sprite = 0;
    t[CENTER + 20].ch_nr = 3; /* 20 tiles away */
    t[CENTER + 20].ch_sprite = 100;
    t[CENTER + 21].ch_nr = 4; /* nobody before */
    t[CENTER + 21].ch_sprite = 100;
    in.advance(client().world.map);
    shift_of(in, 3, 0.0f, &dx, &dy);
    CHECK(dx == 0);
    CHECK(dy == 0);
    shift_of(in, 4, 0.0f, &dx, &dy);
    CHECK(dx == 0);
    CHECK(dy == 0);
}

TEST_CASE("interp: apply moves the items of a draw list by their character's shift")
{
    Interp in;
    cmap *t = map();
    DrawList l;

    t[CENTER + 3].ch_nr = 7;
    t[CENTER + 3].ch_sprite = 100;
    in.advance(client().world.map);
    t[CENTER + 3].obj_xoff = 10;
    in.advance(client().world.map);
    DrawItem a, b;
    a.ch = 7;
    b.ch = 0;
    l.items = {a, b};
    in.apply(l, 0.0f);
    CHECK(l.items[0].xoff == -10);
    CHECK(l.items[1].xoff == 0);
    in.apply(l, 1.0f); /* f = 1 is the tick's own picture: nothing */
    CHECK(l.items[0].xoff == -10);
}

TEST_CASE("interp: the fog moves with the camera, as the floor does")
{
    Interp in;
    cmap *t = map();
    DrawList l;
    DrawItem fog;

    (void)t;
    fog.kind = DrawItem::Weather;
    fog.xoff = -176;
    fog.yoff = 0;
    l.items.push_back(fog);
    in.advance(client().world.map);
    for (int n = 0; n < TILEX * TILEY; n++) { /* the camera steps one tile: the middle tile's place moves */
        client().world.map[n].x++;
    }
    in.advance(client().world.map);
    in.apply(l, 0.5f);
    CHECK(l.items[0].xoff != -176);
    CHECK(l.items[0].xoff == -176 + 8); /* half of the step of 16 pixels */
}
