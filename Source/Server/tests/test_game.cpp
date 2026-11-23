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
        game_clock.set_mode(m);
    }
    ~ClockMode()
    {
        game_clock.set_mode(Clock::Mode::real);
    }
};

TEST_CASE("clock: simulated time starts at the epoch and moves 1/18 s per tick")
{
    ClockMode sim(Clock::Mode::simulated);

    CHECK(game_clock.simulated());
    CHECK(merc_time() == Clock::SIM_EPOCH);
    for (int i = 0; i < TICKS * 3; i++) {
        game_clock.advance();
    }
    CHECK(game_clock.elapsed() == TICKS * 3);
    CHECK(merc_time() == Clock::SIM_EPOCH + 3);
    CHECK(merc_cpu_centis() == 0); /* CPU time stands still */
}

TEST_CASE("clock: real time is the system clock")
{
    ClockMode real(Clock::Mode::real);
    time_t before = time(NULL);

    CHECK_FALSE(game_clock.simulated());
    CHECK(merc_time() >= before);
    CHECK(merc_time() <= time(NULL));
}

/* Game::step() itself is covered by test_sim.cpp and the golden run: the
   simulation runs every tick through it (it needs the full start-up). */
