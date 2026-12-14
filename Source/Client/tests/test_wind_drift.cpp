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
 * The wind as drawn (gfx/wind_drift.h): eased to what the server told, the clouds carried by it, rain leaning with it.
 */
#include "doctest.h"

#include <cmath>

#include "gfx/wind_drift.h"

namespace {

/* seconds on, in the small steps a frame makes (a step is held to a quarter second) */
void run(WindDrift &w, float seconds)
{
    for (float t = 0; t < seconds - 0.001f; t += 0.05f) {
        w.step(0.05f);
    }
}

} // namespace

TEST_CASE("wind: the first thing the server tells is taken at once, later changes are eased")
{
    WindDrift w;

    w.tell(200, 70);
    CHECK(w.direction == doctest::Approx(200.0f));
    CHECK(w.strength == doctest::Approx(70.0f));

    w.tell(220, 20);
    run(w, 0.5f); /* 20 degrees a second, 8 percent a second */
    CHECK(w.direction == doctest::Approx(210.0f));
    CHECK(w.strength == doctest::Approx(66.0f));
    run(w, 10.0f);
    CHECK(w.direction == doctest::Approx(220.0f));
    CHECK(w.strength == doctest::Approx(20.0f));
}

TEST_CASE("wind: it turns the short way round, across north")
{
    WindDrift w;

    w.tell(350, 30);
    w.tell(10, 30);
    run(w, 0.5f);
    CHECK(w.direction == doctest::Approx(0.0f).epsilon(0.01)); /* 350 + 10, not 350 - 340 */
    run(w, 0.5f);
    CHECK(w.direction == doctest::Approx(10.0f).epsilon(0.01));
    w.tell(350, 30);
    run(w, 1.0f);
    CHECK(w.direction == doctest::Approx(350.0f).epsilon(0.01));
}

TEST_CASE("wind: the clouds are carried the way it blows and never jump when it changes")
{
    WindDrift w;

    w.tell(0, 0);
    run(w, 1.0f);
    CHECK(w.cloud[0] == doctest::Approx(WindDrift::SPEED_CALM));
    CHECK(w.cloud[1] == doctest::Approx(0.0f).epsilon(0.001));

    w.tell(90, 100); /* a gale from the other quarter */
    float last[2] = {w.cloud[0], w.cloud[1]};
    float most = 0;

    for (int i = 0; i < 1200; i++) {
        w.step(1.0f / 60.0f);
        most = std::fmax(most, std::fmax(std::fabs(w.cloud[0] - last[0]), std::fabs(w.cloud[1] - last[1])));
        last[0] = w.cloud[0];
        last[1] = w.cloud[1];
    }
    CHECK(most <
          (WindDrift::SPEED_CALM + WindDrift::SPEED_GALE) / 60.0f + 1e-4f); /* never faster than a frame's worth */
    CHECK(w.cloud[1] > 1.0f);                                               /* turned toward +y */
}

TEST_CASE("wind: rain leans away from the wind, more in a strong one, and not at all in none")
{
    WindDrift w;

    w.tell(0, 0);
    CHECK(w.slant() == doctest::Approx(0.0f));
    w.tell(0, 50); /* blowing toward +x of the map, which is to the right on the screen */
    run(w, 10.0f);
    CHECK(w.slant() < -0.2f);
    w.tell(0, 25);
    run(w, 5.0f);
    CHECK(w.slant() > -0.2f);
    CHECK(w.slant() < 0.0f);
    w.tell(180, 50); /* the other way */
    run(w, 25.0f);
    CHECK(w.slant() > 0.2f);
    w.tell(135, 50); /* along the screen's vertical: +y minus +x: no sideways lean */
    run(w, 25.0f);
    CHECK(w.slant() == doctest::Approx(0.0f).epsilon(0.01));
}
