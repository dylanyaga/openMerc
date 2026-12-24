/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "core/server.h"
#include "game/npc/brain_data.h"
#include "game/npc/driver.h"
#include "game/npc/npc.h"
#include "game/npc/brains/city_attack_brain.h"
#include "app/game_log.h"

/* a blow at him, or among others, changes nothing: he goes on to the city and fights who is nearest */
int CityAttackBrain::on_got_hit(Npc, Character, int) const
{
    return 1;
}

int CityAttackBrain::on_got_miss(Npc, Character) const
{
    return 1;
}

int CityAttackBrain::on_see_hit(Npc, Character, Character) const
{
    return 1;
}

int CityAttackBrain::on_see_miss(Npc, Character, Character) const
{
    return 1;
}

int CityAttackBrain::on_see(Npc npc, Character other) const
{
    if (!npc.sees(other)) {
        return 1; // processed it: we cannot see him, so ignore him
    }
    take_closer_enemy(npc, other);

    return 1;
}

int CityAttackBrain::high(Npc npc) const
{
    int co;

    if (heal_self(npc)) {
        return 1;
    }

    if (spells_on_self(npc)) {
        return 1;
    }

    // generic endurance management
    if (npc->attack_cn && npc->a_end > 10000) {
        if (npc->mode != 2) {
            npc->mode = 2;
            npc.update();
        }
    } else if (npc->a_end > 10000) {
        if (npc->mode != 1) {
            npc->mode = 1;
            npc.update();
        }
    } else if (npc->mode != 0) {
        npc->mode = 0;
        npc.update();
    }

    // fight management
    if ((co = npc->attack_cn)) // we're fighting
    {
        if (co && npc->a_hp < npc->hp[ST_TOTAL] * 600) // we're losing
        {
            if (npc.try_spell(Character(co), SK_BLAST)) {
                return 1;
            }
        }

        if (fight_spells(npc, Character(co))) {
            return 1;
        }
    }

    return 0;
}

static int npc_moveto(Character cn, int x, int y)
{
    const CityAttackData data(cn);
    const int failed = data.failedmoves();
    const auto go = [&](int to_x, int to_y, int tries) {
        if (failed >= tries || !npc_check_target(to_x, to_y)) {
            return false;
        }
        data.set_failedmoves(failed + 1);
        cn->goto_x = to_x;
        cn->goto_y = to_y;
        return true;
    };

    if (abs(cn->x - x) < 3 && abs(cn->y - y) < 3) {
        data.set_failedmoves(0);
        return 1;
    }
    if (go(x, y, 1)) {
        return 0;
    }
    /* the place itself is taken, or he did not get there: the ones around it, further off the more often he failed */
    for (int dx = 0, tries = 1; dx < 3; dx++) {
        for (int dy = 0; dy < 3; dy++, tries++) {
            if (go(x + dx, y + dy, tries) || go(x - dx, y + dy, tries) || go(x + dx, y - dy, tries) ||
                go(x - dx, y - dy, tries)) {
                return 0;
            }
        }
    }
    data.set_failedmoves(0);

    return 0;
}

static int npc_cityattack_wait(Character cn)
{
    if ((globals()->mdtime % 28800) < 20) {
        return 1;
    }

    return 0;
}

int CityAttackBrain::state(Npc npc) const
{
    return CityAttackData(npc).state();
}

void CityAttackBrain::set_state(Npc npc, int state) const
{
    CityAttackData(npc).set_state(state);
}

/* the way into the city, a place for each state; at the gate they wait for the hour to attack */
static constexpr struct {
    int x, y;
} WAY[] = {{456, 356}, {447, 356}, {447, 362}, {474, 362}, {0, 0}, /* wait */
           {486, 362}, {509, 362}, {526, 362}, {531, 386}, {534, 403}};

bool CityAttackBrain::step(Npc npc, int state) const
{
    if (state < 0 || state >= (int)ARRAYSIZE(WAY)) {
        return false;
    }
    return WAY[state].x ? npc_moveto(npc, WAY[state].x, WAY[state].y) != 0 : npc_cityattack_wait(npc) != 0;
}
