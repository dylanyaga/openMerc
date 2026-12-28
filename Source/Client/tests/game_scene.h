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
 * The game as a test plays it: an empty world, the windows at their default
 * places, a keyboard, a socket, a renderer and a sound that record.
 */
#ifndef OPENMERC_GAME_SCENE_H
#define OPENMERC_GAME_SCENE_H

#include "interface_doubles.h"
#include "null_platform.h"
#include "platform/keys.h"
#include "game/mouse.h"
#include "game/purse.h"
#include "game/world_copy.h"
#include "app/settings.h"

namespace {

/* a keyboard and a clock the test sets */
struct HeldPlatform : NullPlatform {
    int held = 0; /* one VK_ code */
    unsigned now = 0;
    int key_down(int vk) override
    {
        return vk == held;
    }
    unsigned int ticks_ms(void) override
    {
        return now;
    }
};

/* two things have a picture: a stick and a wall */
struct Pictures : WithRenderer {
    enum : int {
        CANDLE = 100, /* four pixels wide and 45 high */
        WALL = 101    /* a tile wide and 64 high */
    };
    bool on_sprite(int nr, int right, int below, int beside) override
    {
        const int half = nr == CANDLE ? 2 : nr == WALL ? 16 : -100, high = nr == CANDLE ? 45 : 64;

        return right >= -half - beside && right < half + beside && below >= -high - beside && below < beside;
    }
};

/* an empty world whose tile (x, y) of the window lies at (100 + x, 200 + y) of the map, the default windows */
struct GameScene {
    WithRenderer rr;
    WithSocket net;
    WithSound sound;
    HeldPlatform keys;
    Platform *old = app().platform;
    cmap *tiles;

    GameScene()
    {
        static cmap map[TILEX * TILEY];

        tiles = map;
        app().platform = &keys;
        app().init_done = 1;
        client().settings = Settings{};
        fresh_world();
        client().chat = Chat{};
        client().screen = ScreenState{};
        client().quest_log = QuestLog{};
        client().quest_page = QuestPage{};
        client().input = InputState{};
        client().logout = Logout{};
        client().purse.key(VK_ESCAPE);
        client().autowalk.mouse(-1, -1, MS_MOVE);
        for (int n = 0; n < TILEX * TILEY; n++) {
            map[n] = cmap{};
            map[n].x = (unsigned short)(100 + n % TILEX);
            map[n].y = (unsigned short)(200 + n / TILEX);
        }
        client().world.map = map;
        modern();
    }
    ~GameScene()
    {
        client().world.map = nullptr;
        app().platform = old;
    }
    cmap &tile(int x, int y)
    {
        return tiles[x + y * TILEX];
    }
    /* the canvas point in the middle of a tile's floor */
    static void point_of(int x, int y, int *cx, int *cy)
    {
        const Layout &l = client().layout;

        *cx = 16 * (x + y) + l.view_x - (TILEX - 34) / 2 * 32 + 32 - 176; /* (draw_frame draws the world 176 left) */
        *cy = 8 * (x - y) + l.view_y - 8;
    }
    void click_tile(int x, int y, int state = MS_LB_UP)
    {
        int cx, cy;

        point_of(x, y, &cx, &cy);
        mouse(cx, cy, state);
        REQUIRE(ui_window_at(cx, cy) == -1);
    }
    /* what the client asked the server for since the last call, in words */
    std::string sent()
    {
        return net.sent();
    }
};

} // namespace

#endif
