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
 * The wind as the weather's pictures use it: the server's wind (a direction and a strength, changed every few
 * seconds in steps) eased to what is drawn now, so nothing jumps when it changes, and the distance the clouds have
 * been carried since the start (the sum of the wind's speed over time, so a change of wind turns them without a
 * jump). The GPU renderer owns one (GpuRenderer::wind) and hands cloud[] and slant() to the shaders.
 */
#ifndef OPENMERC_WIND_DRIFT_H
#define OPENMERC_WIND_DRIFT_H

#include <cmath>

struct WindDrift {
    /* what is drawn now: the direction in degrees (0 = toward +x of the map, 90 = toward +y) and the strength,
       0..100; the start is a light wind from the west so that a server that tells none still moves the clouds */
    float direction = 30.0f, strength = 40.0f;
    float cloud[2] = {0, 0}; /* the clouds' offset, in the units the shader's noise uses */

    /* what the server told; the first thing it tells is taken at once */
    void tell(int dir, int force)
    {
        goal_direction_ = (float)dir;
        goal_strength_ = (float)force;
        if (!told_) {
            direction = goal_direction_;
            strength = goal_strength_;
            told_ = true;
        }
    }

    /* dt seconds on: ease toward what was told and carry the clouds */
    void step(float dt)
    {
        dt = dt < 0.0f ? 0.0f : dt > 0.25f ? 0.25f : dt;
        float turn = std::fmod(goal_direction_ - direction + 540.0f, 360.0f) - 180.0f; /* the short way, -180..180 */
        const float most_turn = TURN_RATE * dt, most_build = BUILD_RATE * dt;

        turn = turn > most_turn ? most_turn : turn < -most_turn ? -most_turn : turn;
        direction = std::fmod(direction + turn + 360.0f, 360.0f);
        const float build = goal_strength_ - strength;

        strength += build > most_build ? most_build : build < -most_build ? -most_build : build;
        const float rad = direction * 0.01745329f, speed = SPEED_CALM + SPEED_GALE * strength / 100.0f;

        cloud[0] += std::cos(rad) * speed * dt;
        cloud[1] += std::sin(rad) * speed * dt;
    }

    /* how far a falling drop leans on the screen (the rain's streak is x = slant * height above where it lands):
       positive leans to the right, that is the wind blows to the left; none in no wind */
    float slant() const
    {
        const float rad = direction * 0.01745329f;
        /* a map step in x or in y both go right on the screen (and one down, one up): the wind's way along the
           screen is the sum */
        const float screen_x = (std::cos(rad) + std::sin(rad)) * 0.70710678f;
        const float force = strength >= 50.0f ? 1.0f : strength / 50.0f;

        return -MAX_SLANT * screen_x * force;
    }

    /* which way the wind pushes things on the screen, -1 (to the left) .. 1 (to the right), full from half strength */
    float lean() const
    {
        const float rad = direction * 0.01745329f;
        const float screen_x = (std::cos(rad) + std::sin(rad)) * 0.70710678f;

        return screen_x * (strength >= 50.0f ? 1.0f : strength / 50.0f);
    }

    static constexpr float TURN_RATE = 20.0f;  /* degrees a second the drawn direction follows the told one */
    static constexpr float BUILD_RATE = 8.0f;  /* percent a second the drawn strength follows */
    static constexpr float SPEED_CALM = 0.15f; /* the clouds' speed with no wind, and the gain with a gale */
    static constexpr float SPEED_GALE = 1.1f;
    static constexpr float MAX_SLANT = 0.4f;

  private:
    float goal_direction_ = 30.0f, goal_strength_ = 40.0f;
    bool told_ = false;
};

#endif
