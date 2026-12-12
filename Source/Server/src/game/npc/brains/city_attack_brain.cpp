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

// NOTE: Even though we don't use the data[] array, we may only use it as it is used in driver.c, since a lot
//	 of other functions rely on the data in there being either absent or correct.

// data[0] to data[24] are safe to use:

// data[0] = state
// data[1] = failed movetos

// data[29] to data[41] are safe to use:

// data[50] to data[70] are safe to use:

static int npc_cityattack_gotattack(Character cn, Character co)
{
    return 1;
}

static int npc_cityattack_seeattack(Character cn, Character cc, Character co)
{
    if (cn.sees(co)) {
        ;
    }
    if (cn.sees(cc)) {
        ;
    }

    return 1;
}

int CityAttackBrain::on_got_hit(Npc npc, Character attacker, int) const
{
    return npc_cityattack_gotattack(npc, attacker);
}

int CityAttackBrain::on_got_miss(Npc npc, Character attacker) const
{
    return npc_cityattack_gotattack(npc, attacker);
}

int CityAttackBrain::on_see_hit(Npc npc, Character attacker, Character victim) const
{
    return npc_cityattack_seeattack(npc, attacker, victim);
}

int CityAttackBrain::on_see_miss(Npc npc, Character attacker, Character victim) const
{
    return npc_cityattack_seeattack(npc, attacker, victim);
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
    int dx, dy, tries;

    if (abs(cn->x - x) < 3 && abs(cn->y - y) < 3) {
        CityAttackData(cn).set_failedmoves(0);
        return 1;
    }

    if (CityAttackData(cn).failedmoves() == 0 && npc_check_target(x, y)) {
        CityAttackData(cn).set_failedmoves(CityAttackData(cn).failedmoves() + 1);
        cn->goto_x = x;
        cn->goto_y = y;
        return 0;
    }

    for (dx = 0, tries = 1; dx < 3; dx++) {
        for (dy = 0; dy < 3; dy++, tries++) {
            if (CityAttackData(cn).failedmoves() < tries && npc_check_target(x + dx, y + dy)) {
                CityAttackData(cn).set_failedmoves(CityAttackData(cn).failedmoves() + 1);
                cn->goto_x = x + dx;
                cn->goto_y = y + dy;
                return 0;
            }
            if (CityAttackData(cn).failedmoves() < tries && npc_check_target(x - dx, y + dy)) {
                CityAttackData(cn).set_failedmoves(CityAttackData(cn).failedmoves() + 1);
                cn->goto_x = x - dx;
                cn->goto_y = y + dy;
                return 0;
            }
            if (CityAttackData(cn).failedmoves() < tries && npc_check_target(x + dx, y - dy)) {
                CityAttackData(cn).set_failedmoves(CityAttackData(cn).failedmoves() + 1);
                cn->goto_x = x + dx;
                cn->goto_y = y - dy;
                return 0;
            }
            if (CityAttackData(cn).failedmoves() < tries && npc_check_target(x - dx, y - dy)) {
                CityAttackData(cn).set_failedmoves(CityAttackData(cn).failedmoves() + 1);
                cn->goto_x = x - dx;
                cn->goto_y = y - dy;
                return 0;
            }
        }
    }

    CityAttackData(cn).set_failedmoves(0);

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

bool CityAttackBrain::step(Npc npc, int state) const
{
    int ret = 0;

    switch (state) {
    case 0:
        ret = npc_moveto(npc, 456, 356);
        break;
    case 1:
        ret = npc_moveto(npc, 447, 356);
        break;
    case 2:
        ret = npc_moveto(npc, 447, 362);
        break;
    case 3:
        ret = npc_moveto(npc, 474, 362);
        break;
    case 4:
        ret = npc_cityattack_wait(npc);
        break;
    case 5:
        ret = npc_moveto(npc, 486, 362);
        break;
    case 6:
        ret = npc_moveto(npc, 509, 362);
        break;
    case 7:
        ret = npc_moveto(npc, 526, 362);
        break;
    case 8:
        ret = npc_moveto(npc, 531, 386);
        break;
    case 9:
        ret = npc_moveto(npc, 534, 403);
        break;
    }
    return ret != 0;
}
