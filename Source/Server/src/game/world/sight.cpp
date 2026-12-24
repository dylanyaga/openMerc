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
 * Sight: whether and how well a character sees another character or an
 * item (stealth, perception, invisibility, light, line of sight through
 * game().visibility), and the light a character makes out. Declared in
 * core/entity/character.h.
 */
#include <stdlib.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "core/entity.h"
#include "app/game.h"

int Character::sees(Character co) const
{
    Character c = *this;
    int d, d1, d2, light, rd;
    unsigned long long prof;

    if (c == co) {
        return 1;
    }

    if (co->used != USE_ACTIVE) {
        return 0;
    }
    if (co.is_invisible() && c.invis_level() < co.invis_level()) {
        return 0;
    }
    if (co.is_body()) {
        return 0;
    }

    prof = game().profiler.start();

    // raw distance:
    d1 = abs(c->x - co->x);

    d2 = abs(c->y - co->y);

    rd = d = (d1 * d1 + d2 * d2) / (game().visibility.scale() * game().visibility.scale());

    if (d > 1000) {
        game().profiler.stop(21, prof);
        return 0;
    } // save some time...

    // modify by perception and stealth:
    if (co->mode == 0) {
        d = (d * (co->skill[SK_STEALTH][ST_TOTAL] + 20)) / 20;
    } else if (co->mode == 1) {
        d = (d * (co->skill[SK_STEALTH][ST_TOTAL] + 50)) / 50;
    } else {
        d = (d * (co->skill[SK_STEALTH][ST_TOTAL] + 100)) / 100;
    }

    d -= c->skill[SK_PERCEPT][ST_TOTAL] * 2;

    // modify by light:
    if (!c.has(CF_INFRARED)) {
        light = max(Tile::at(co->x, co->y)->light, Tile::at(co->x, co->y).daylight());
        light = c.light_seen(light);

        if (light == 0) {
            game().profiler.stop(21, prof);
            return 0;
        }
        if (light > 64) {
            light = 64;
        }
        d += (64 - light) * 2;
    }

    if (rd < 3 && d > 70) {
        d = 70;
    }
    if (d > 200) {
        game().profiler.stop(21, prof);
        return 0;
    }

    if (!game().visibility.can_see(c, c->x, c->y, co->x, co->y, game().visibility.sight_range())) {
        game().profiler.stop(21, prof);
        return 0;
    }

    game().profiler.stop(21, prof);

    if (d < 1) {
        return 1;
    }

    return d;
}

bool Character::can_talk_to(Character co) const
{
    const auto indoors = [](Character c) {
        return Tile(c.pos()).has(MF_INDOORS);
    };

    return distance_to(co) <= TALK_RANGE && indoors(*this) == indoors(co) && sees(co);
}

int Character::sees(Item it) const
{
    Character c = *this;
    int d, d1, d2, light, rd;
    unsigned long long prof;

    if (it->used != USE_ACTIVE) {
        return 0;
    }

    // raw distance:
    d1 = abs(c->x - it->x);

    d2 = abs(c->y - it->y);

    rd = d = (d1 * d1 + d2 * d2) / (game().visibility.scale() * game().visibility.scale());

    if (d > 1000) {
        return 0; // save some time...
    }
    prof = game().profiler.start();

    // modify by perception
    d += 50 - c->skill[SK_PERCEPT][ST_TOTAL] * 2;

    // modify by light:
    if (!c.has(CF_INFRARED)) {
        light = max(Tile::at(it->x, it->y)->light, Tile::at(it->x, it->y).daylight());
        light = c.light_seen(light);

        if (light == 0) {
            game().profiler.stop(22, prof);
            return 0;
        }
        if (light > 64) {
            light = 64;
        }
        d += (64 - light) * 3;
    }

    if (it->flags & IF_HIDDEN) {
        d += HiddenData(it).difficulty();
    } else if (rd < 3 && d > 200) {
        d = 200;
    }

    if (d > 200) {
        game().profiler.stop(22, prof);
        return 0;
    }

    if (!game().visibility.can_see(c, c->x, c->y, it->x, it->y, game().visibility.sight_range())) {
        game().profiler.stop(22, prof);
        return 0;
    }

    game().profiler.stop(22, prof);

    if (d < 1) {
        return 1;
    }

    return d;
}

int Character::light_seen(int light) const
{
    Character c = *this;
    int val;

    if (light == 0 && c->skill[SK_PERCEPT][ST_TOTAL] > 150) {
        light = 1;
    }

    val = light * min(c->skill[SK_PERCEPT][ST_TOTAL], 10) / 10;

    if (val > 255) {
        val = 255;
    }

    if (c.has(CF_INFRARED) && val < 5) {
        val = 5;
    }

    return val;
}
