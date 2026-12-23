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
 * The game clock (game.cpp).
 */
#include "testutil.h"

#include <csignal>
#include <time.h>
#include <unistd.h>

#include "core/server.h"
#include "fixture.h"
#include "app/app.h"
#include "app/game.h"
#include "app/profiler.h"
#include "app/serve.h"
#include "game/npc/driver.h"
#include "characterize.h"

/* put the global clock back afterwards (other tests use real time) */
struct ClockMode {
    explicit ClockMode(Clock::Mode m)
    {
        game().clock.set_mode(m);
    }
    ~ClockMode()
    {
        game().clock.set_mode(Clock::Mode::real);
    }
};

TEST_CASE("clock: simulated time starts at the epoch and moves 1/18 s per tick")
{
    ClockMode sim(Clock::Mode::simulated);

    CHECK(game().clock.simulated());
    CHECK(merc_time() == Clock::SIM_EPOCH);
    for (int i = 0; i < TICKS * 3; i++) {
        game().clock.advance();
    }
    CHECK(game().clock.elapsed() == TICKS * 3);
    CHECK(merc_time() == Clock::SIM_EPOCH + 3);
    CHECK(merc_cpu_centis() == 0); /* CPU time stands still */
}

TEST_CASE("clock: real time is the system clock")
{
    ClockMode real(Clock::Mode::real);
    time_t before = time(NULL);

    CHECK_FALSE(game().clock.simulated());
    CHECK(merc_time() >= before);
    CHECK(merc_time() <= time(NULL));
}

/* Game::step() itself is covered by test_sim.cpp: the
   simulation runs every tick through it (it needs the full start-up). */

TEST_CASE("tick counters: the speed table column cycles 0..19, characters are woken in turn")
{
    ClockMode sim(Clock::Mode::simulated); /* CPU time stands still: no load measured */
    TickCounters t;

    for (int n = 0; n < 45; n++) {
        CHECK(t.cycle() == n % 20);
        t.advance();
    }

    CHECK(t.next_to_wake() == 1);
    CHECK(t.next_to_wake() == 2);
    for (int n = 3; n < MAXCHARS - 1; n++) {
        t.next_to_wake();
    }
    CHECK(t.next_to_wake() == MAXCHARS - 1);
    CHECK(t.next_to_wake() == 1); /* and round again */
}

TEST_CASE("map: taking the lights away and putting them back are timed as their own profiler tasks")
{
    BlankWorld w;
    ensure_see_map();
    const int litan = 1352;
    stand(litan, 500, 500);
    Listener told(MAXPLAYER - 1);
    told.attach(litan);
    world.chars[litan].flags |= CF_PROF;

    for (bool on : {false, true}) {
        CAPTURE(on);
        game().profiler.clear();
        if (on) {
            game().map.add_lights(500, 500);
        } else {
            game().map.remove_lights(500, 500);
        }
        told.text();
        for (int n = 0; n < TICKS * Profiler::PROF_FREQ; n++) {
            game().profiler.tick();
        }
        std::string report = told.text();
        CHECK((report.find("remove_lights") != std::string::npos) == !on);
        CHECK((report.find("add_lights") != std::string::npos) == on);
    }
}

namespace {

/* the stop signals' handlers put back afterwards */
struct StopSignals {
    sighandler_t term = std::signal(SIGTERM, SIG_DFL), intr = std::signal(SIGINT, SIG_DFL),
                 quit = std::signal(SIGQUIT, SIG_DFL);

    ~StopSignals()
    {
        std::signal(SIGTERM, term);
        std::signal(SIGINT, intr);
        std::signal(SIGQUIT, quit);
    }
};

} // namespace

TEST_CASE(
        "stopping: a signal that comes while a log line is being written only asks the loop to leave; the loop logs it")
{
    StopSignals handlers;
    TempDir d;
    std::string file = (d.path / "server.log").string();

    REQUIRE(app().log.open(file.c_str(), false) == 0);
    quit_on_signals();
    alarm(20); /* a handler that waits for the log's lock never returns */
    app().log.locked([] { raise(SIGTERM); });
    alarm(0);
    CHECK(app().quitting());
    CHECK(read_file(file).find("Got signal") == std::string::npos);

    BlankWorld w;
    capture_stdout([] { game().run(); });
    CHECK(read_file(file).find("Got signal to terminate") != std::string::npos);
    CHECK(read_file(file).find("Leaving main loop") != std::string::npos);
}

TEST_CASE("starting: a server.pid that cannot be written is told in the log; one that can holds this process's number")
{
    BlankWorld w;

    fs::create_directory("server.pid");
    CHECK(has(logged([] { init_world(1, 1); }), "WARNING: cannot write server.pid"));
    fs::remove("server.pid");
    CHECK_FALSE(has(logged([] { init_world(1, 1); }), "server.pid"));
    CHECK(atoi(read_file("server.pid").c_str()) == (int)getpid());
}
