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
 * The game loop and clock (game.h): what was cmd_serve's main loop and
 * game_loop() in serve.cpp, the simulation's copy of the tick and shutdown
 * steps in sim.cpp, and the clock seams merc_time()/merc_cpu_centis().
 */
#include <functional>
#include <new>
#include <string>
#include <vector>
#include <time.h>
#include <sys/time.h>

#include "core/server.h"
#include "net/connection.h"
#include "storage/storage.h"
#include "app/game.h"
#include "game/quests/quests.h"
#include "core/world.h"
#include "net/netserver.h"
#include "app/console.h"
#include "app/app.h"
#include "app/game_log.h"
#include "app/serve.h"

Game the_game;

Game::Game() : quests(std::make_unique<Quests>())
{}

Game::~Game() = default;

void Game::reset(void)
{
    the_game.~Game();
    new (&the_game) Game();
}

time_t Clock::now(void) const
{
    if (mode == Mode::simulated) {
        return (time_t)(SIM_EPOCH + ticks / TICKS);
    }
    return time(NULL);
}

long Clock::cpu_centis(void) const
{
    if (mode == Mode::simulated) {
        return 0; /* load statistics stay unchanged */
    }
    return (long)(clock() / (CLOCKS_PER_SEC / 100));
}

time_t merc_time(void)
{
    return game().clock.now();
}

long merc_cpu_centis(void)
{
    return game().clock.cpu_centis();
}

/* microseconds, wall clock (pacing) */
static long long timel(void)
{
    struct timeval tv;

    gettimeofday(&tv, NULL);

    return (long long)tv.tv_sec * (long long)1000000 + (long long)tv.tv_usec;
}

void Game::step(void)
{
    unsigned long long prof;

    /* every 4096 ticks (~4 minutes): re-read the message of the day, and
	   ask the kernel to write the world files back */
    if ((globals()->ticker & 4095) == 0) {
        game().motd.load();
        storage().sync(false);
    }

    if (globals()->ticker % TICKS == 0) {
        auto strength = [this](const Zone &z, int kind) {
            return zone_strength(z, kind);
        };

        weather.advance(zones.list, season_of(globals()->mdday), (uint64_t)globals()->ticker);
        wetness.advance(zones.list, strength);
        snow_cover.advance(zones.list, strength);
    }
    prof = game().profiler.start();
    tick();
    game().profiler.stop(25, prof);
    storage().tick(); /* sqlite: a world snapshot now and then */
    prof = game().profiler.start();
    compress_ticks();
    game().profiler.stop(44, prof);

    clock.advance();
}

void Game::log_everyone_out(void)
{
    int n;

    for (n = 1; n < MAXPLAYER; n++) {
        if (game().net.connection(n).sock) {
            game().login.log_out(Character(game().net.connection(n).usnr), n, LO_SHUTDOWN);
        }
    }
}

void Game::pace(void)
{
    struct timespec ts;
    long long now;
    int tdiff;
    unsigned long long prof;

    if (next_tick == 0) {
        next_tick = timel();
    }

    now = timel();
    if (now > next_tick) {
        next_tick += TICK;

        step();

        now = timel();
        if (now > next_tick + TICK * seconds(10)) // serious slowness, do something about that
        {
            xlog("Server too slow");
            next_tick = now;
        }
    }

    /* the network on every 8th tick (as the original) */
    if (globals()->ticker % 8 == 0) {
        net.io();
    }

    now = timel();
    tdiff = next_tick - now;
    if (tdiff < 1) {
        return;
    }

    /* sleep until the next tick is due (tdiff microseconds) */
    ts.tv_sec = tdiff / 1000000;
    ts.tv_nsec = (tdiff % 1000000) * 1000L;
    prof = game().profiler.start();
    nanosleep(&ts, NULL);
    game().profiler.stop(43, prof);
}

void Game::run(void)
{
    int ltimer = 0;

    while (true) {
        pace();
        app().console.poll();
        app().web.poll();
        if (!app().quitting()) {
            app().checkpoints.poll();
            continue;
        }

        /* shutting down: log everyone out, keep going a little so they get
		   the message, then leave */
        if (ltimer == 0) {
            app().log.set_echo(LogEcho::all); /* show the shutdown */
            if (app().quit_by_signal()) {
                xlog("Got signal to terminate. Shutdown initiated...");
            }
            log_everyone_out();
            xlog("Sending shutdown message");
        }
        ltimer++;
        if (ltimer > SHUTDOWN_TICKS) {
            xlog("Leaving main loop");
            // savety measure only. Players should be out already
            net.close_clients();
            return;
        }
    }
}
