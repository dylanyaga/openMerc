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
 * The animation motions (game/motions/motion.h): when a motion's last frame is
 * done, the character shows an idle frame for its facing (or whatever it
 * starts next): think() puts the idle frame in before anything else can
 * read the status. (Motions once had a restart frame, written there first;
 * it never reached a client and is gone.)
 */
#include "testutil.h"

#include "core/server.h"
#include "fixture.h"
#include "app/game.h"
#include "game/actions/action.h"
#include "game/npc/driver.h"

#include <string>

namespace {

/* back in the middle of the arena, idle, no orders, a frame every tick */
void stand_still(Character c)
{
    game().map.remove(c);
    c->x = c->tox = ARENA_X;
    c->y = c->toy = ARENA_Y;
    Tile::at(ARENA_X, ARENA_Y)->ch = (unsigned)c.nr();
    c->status = 0;
    c->speed = 0;
    c.stop_walking();
    c->misc_action = DR_IDLE;
}

} // namespace

TEST_CASE("motions: after a motion's last frame the status is the idle frame")
{
    BlankWorld w;
    const Character c = make_npc({.name = "Bob"});
    /* the last frame of every motion: walks, turns, misc actions */
    const int lasts[] = {23,  31,  39,  47,  59,  71,  83,  95,  99,  103, 107, 111, 115, 119,
                         123, 127, 131, 135, 139, 143, 147, 151, 155, 159, 167, 175, 183, 191};
    /* the idle frame for each facing (Character::reset_status) */
    const int idle[9] = {-1, 3, 2, 0, 1, 4, 5, 6, 7}; /* by DX_: right, left, up, down, lu, ld, ru, rd */

    for (int last : lasts) {
        stand_still(c); /* the walks step onto a free tile around him */
        c->dir = DX_DOWN;
        c->status = (short)last;
        c->status2 = ACT_BOW; /* the misc motions end with a bow: no target needed */

        c.act();

        INFO("last frame " << last << ", facing " << (int)c->dir << ", status " << c->status);
        REQUIRE(c->dir >= DX_RIGHT);
        REQUIRE(c->dir <= DX_RIGHTDOWN);
        CHECK(c->status == idle[c->dir]);
    }
}

TEST_CASE("motions: every frame of a motion, and what its last one does")
{
    BlankWorld w;
    const Character c = make_npc({.name = "Bob"});
    struct Expect {
        int first, last, dx, dy, dir; /* dir 0: no turn */
        bool misc;
    };
    const Expect motions[] = {{16, 23, 0, -1, 0, false},
                              {24, 31, 0, 1, 0, false},
                              {32, 39, -1, 0, 0, false},
                              {40, 47, 1, 0, 0, false},
                              {48, 59, -1, -1, 0, false},
                              {60, 71, -1, 1, 0, false},
                              {72, 83, 1, -1, 0, false},
                              {84, 95, 1, 1, 0, false},
                              {96, 99, 0, 0, DX_LEFTUP, false},
                              {100, 103, 0, 0, DX_LEFT, false},
                              {104, 107, 0, 0, DX_RIGHTUP, false},
                              {108, 111, 0, 0, DX_RIGHT, false},
                              {112, 115, 0, 0, DX_LEFTDOWN, false},
                              {116, 119, 0, 0, DX_LEFT, false},
                              {120, 123, 0, 0, DX_RIGHTDOWN, false},
                              {124, 127, 0, 0, DX_RIGHT, false},
                              {128, 131, 0, 0, DX_LEFTUP, false},
                              {132, 135, 0, 0, DX_UP, false},
                              {136, 139, 0, 0, DX_LEFTDOWN, false},
                              {140, 143, 0, 0, DX_DOWN, false},
                              {144, 147, 0, 0, DX_RIGHTUP, false},
                              {148, 151, 0, 0, DX_UP, false},
                              {152, 155, 0, 0, DX_RIGHTDOWN, false},
                              {156, 159, 0, 0, DX_DOWN, false},
                              {160, 167, 0, 0, 0, true},
                              {168, 175, 0, 0, 0, true},
                              {176, 183, 0, 0, 0, true},
                              {184, 191, 0, 0, 0, true}};
    for (const Expect &e : motions) {
        CAPTURE(e.first);
        stand_still(c);
        c->dir = DX_DOWN;
        c->status = (short)e.first;
        c->status2 = ACT_BOW;
        c->cerrno = ERR_NONE;
        int x = c->x, y = c->y;
        for (int f = e.first; f < e.last; f++) { /* each frame moves on by one */
            c.act();
            CHECK(c->status == f + 1);
        }
        std::string log = logged([&] { c.act(); }); /* the last frame */
        CHECK(c->x == x + e.dx);
        CHECK(c->y == y + e.dy);
        CHECK(c->dir == (e.dir ? e.dir : DX_DOWN));
        CHECK(c->cerrno == ERR_SUCCESS);
        CHECK(has(log, "Bows") == e.misc);
    }
    /* frames 8-15 and 192 on belong to no motion: logged, back to idle */
    for (int bad : {8, 15, 192}) {
        stand_still(c);
        c->status = (short)bad;
        std::string log = logged([&] { c.act(); });
        CHECK(has(log, "Unknown character status"));
        CHECK(c->status == 0);
    }
}

TEST_CASE("motions: a walk starts at its direction's first frame, towards the next tile")
{
    BlankWorld w;
    const Character c = make_npc({.name = "Bob"});
    struct Expect {
        int dir, dx, dy, first;
    };
    const Expect walks[] = {{DX_UP, 0, -1, 16},      {DX_DOWN, 0, 1, 24},     {DX_LEFT, -1, 0, 32},
                            {DX_RIGHT, 1, 0, 40},    {DX_LEFTUP, -1, -1, 48}, {DX_LEFTDOWN, -1, 1, 60},
                            {DX_RIGHTUP, 1, -1, 72}, {DX_RIGHTDOWN, 1, 1, 84}};
    for (const Expect &e : walks) {
        CAPTURE(e.dir);
        stand_still(c);
        c->dir = e.dir;
        c->status = 0;
        c.act_move(e.dir);
        CHECK(c->cerrno == ERR_NONE);
        CHECK(c->status == e.first);
        CHECK(c->tox == c->x + e.dx);
        CHECK(c->toy == c->y + e.dy);
        CHECK(Tile::at(c->tox, c->toy)->to_ch == (unsigned)c.nr());
        Tile::at(c->tox, c->toy)->to_ch = 0;
    }
    stand_still(c);
    c->dir = DX_UP;
    c.act_move(0); /* no direction */
    CHECK(c->cerrno == ERR_FAILED);
}

TEST_CASE("motions: a turn starts with the eighth that leads towards the new facing")
{
    BlankWorld w;
    /* the first frame act_turn_step(to) starts, by the facing now: 0 and 9
       are no real direction; facing the target already starts the same
       turn as no real direction */
    const int expect[9][10] = {
            {0},
            /* to DX_RIGHT */ {124, 124, 136, 104, 120, 132, 140, 108, 124, 124},
            /* to DX_LEFT */ {116, 144, 116, 96, 112, 100, 116, 148, 156, 116},
            /* to DX_UP */ {148, 144, 128, 148, 120, 132, 116, 148, 124, 148},
            /* to DX_DOWN */ {156, 152, 136, 96, 156, 100, 140, 108, 156, 156},
            /* to DX_LEFTUP */ {128, 144, 128, 96, 112, 128, 116, 148, 156, 128},
            /* to DX_LEFTDOWN */ {136, 152, 136, 96, 112, 100, 136, 148, 156, 136},
            /* to DX_RIGHTUP */ {144, 144, 128, 104, 120, 132, 140, 144, 124, 144},
            /* to DX_RIGHTDOWN */ {152, 152, 136, 104, 120, 132, 140, 108, 152, 152},
    };
    const Character c = make_npc({.name = "Bob"});
    for (int to = DX_RIGHT; to <= DX_RIGHTDOWN; to++) {
        for (int now = 0; now <= 9; now++) {
            CAPTURE(to);
            CAPTURE(now);
            c->dir = (unsigned char)now;
            c->status = 0;
            c->cerrno = ERR_FAILED;
            c.act_turn_step(to);
            CHECK(c->status == expect[to][now]);
            CHECK(c->cerrno == ERR_NONE);
        }
    }
}
