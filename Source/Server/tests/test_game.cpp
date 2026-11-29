/*
 * The game clock (game.cpp).
 */
#include "testutil.h"

#include <time.h>

#include "core/server.h"
#include "app/game.h"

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

/* Game::step() itself is covered by test_sim.cpp and the golden run: the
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
