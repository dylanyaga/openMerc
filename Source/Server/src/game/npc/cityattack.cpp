/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "core/server.h"
#include "game/npc/driver.h"
#include "game/npc/npc.h"
#include "game/npc/npc_brain.h"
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

static int npc_cityattack_see(Character cn, Character co)
{
    int cc;

    if (!cn.sees(co)) {
        return 1; // processed it: we cannot see him, so ignore him
    }
    if (cn->data[CHD_GROUP] != co->data[CHD_GROUP]) {
        if (!(cc = cn->attack_cn) || cn.distance_to(co) < cn.distance_to(Character(cc))) {
            cn->attack_cn = co.nr();
            cn->goto_x = 0;
        }
    }

    return 1;
}

int CityAttackBrain::msg(Character npc, int type, int dat1, int dat2, int dat3, int dat4) const
{
    switch (type) {
    case NT_GOTHIT:
        return npc_cityattack_gotattack(npc, Character(dat1));
    case NT_GOTMISS:
        return npc_cityattack_gotattack(npc, Character(dat1));
    case NT_DIDHIT:
        return 0;
    case NT_DIDMISS:
        return 0;
    case NT_DIDKILL:
        return 0;
    case NT_GOTEXP:
        return 0;
    case NT_SEEKILL:
        return 0;
    case NT_SEEHIT:
        return npc_cityattack_seeattack(npc, Character(dat1), Character(dat2));
    case NT_SEEMISS:
        return npc_cityattack_seeattack(npc, Character(dat1), Character(dat2));
    case NT_GIVE:
        return 0;
    case NT_SEE:
        return npc_cityattack_see(npc, Character(dat1));
    case NT_DIED:
        return 0;
    case NT_SHOUT:
        return 0;
    case NT_HITME:
        return 0;

    default:
        xlog("Unknown NPC message for %d (%s): %d", npc.nr(), npc->name, type);
        return 0;
    }
}

int CityAttackBrain::high(Character npc) const
{
    int co;

    // heal if hurt
    if (npc->a_hp < npc->hp[ST_TOTAL] * 600) {
        if (npc.try_spell(npc, SK_HEAL)) {
            return 1;
        }
    }

    // generic spell management
    if (npc->a_mana > npc->mana[ST_TOTAL] * 850 && npc->skill[SK_MEDIT][ST_BARE]) {
        if (npc->a_mana > 75000 && npc.try_spell(npc, SK_BLESS)) {
            return 1;
        }
        if (npc.try_spell(npc, SK_PROTECT)) {
            return 1;
        }
        if (npc.try_spell(npc, SK_MSHIELD)) {
            return 1;
        }
        if (npc.try_spell(npc, SK_ENHANCE)) {
            return 1;
        }
        if (npc.try_spell(npc, SK_BLESS)) {
            return 1;
        }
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

        if (co && globals()->ticker > npc.data(NPD_STUNTIME) && npc.try_spell(Character(co), SK_STUN)) {
            npc.set_data(NPD_STUNTIME, globals()->ticker + npc->skill[SK_STUN][ST_TOTAL] + 18 * 8);
            return 1;
        }
        if (npc->a_mana > 75000 && npc.try_spell(npc, SK_BLESS)) {
            return 1;
        }
        if (npc.try_spell(npc, SK_PROTECT)) {
            return 1;
        }
        if (npc.try_spell(npc, SK_MSHIELD)) {
            return 1;
        }
        if (npc.try_spell(npc, SK_ENHANCE)) {
            return 1;
        }
        if (npc.try_spell(npc, SK_BLESS)) {
            return 1;
        }
        if (co && npc.try_spell(Character(co), SK_CURSE)) {
            return 1;
        }
        if (co && globals()->ticker > npc.data(NPD_GHOSTTIME) + seconds(10) && npc.try_spell(Character(co), SK_GHOST)) {
            npc.set_data(NPD_GHOSTTIME, globals()->ticker);
            return 1;
        }

        if (co && Character(co)->armor + 5 > npc->weapon) // blast always if we cannot hurt him otherwise
        {
            if (npc.try_spell(Character(co), SK_BLAST)) {
                return 1;
            }
        }
    }

    return 0;
}

static int npc_moveto(Character cn, int x, int y)
{
    int dx, dy, tries;

    if (abs(cn->x - x) < 3 && abs(cn->y - y) < 3) {
        cn->data[CA_FAILEDMOVES] = 0;
        return 1;
    }

    if (cn->data[CA_FAILEDMOVES] == 0 && npc_check_target(x, y)) {
        cn->data[CA_FAILEDMOVES]++;
        cn->goto_x = x;
        cn->goto_y = y;
        return 0;
    }

    for (dx = 0, tries = 1; dx < 3; dx++) {
        for (dy = 0; dy < 3; dy++, tries++) {
            if (cn->data[CA_FAILEDMOVES] < tries && npc_check_target(x + dx, y + dy)) {
                cn->data[CA_FAILEDMOVES]++;
                cn->goto_x = x + dx;
                cn->goto_y = y + dy;
                return 0;
            }
            if (cn->data[CA_FAILEDMOVES] < tries && npc_check_target(x - dx, y + dy)) {
                cn->data[CA_FAILEDMOVES]++;
                cn->goto_x = x - dx;
                cn->goto_y = y + dy;
                return 0;
            }
            if (cn->data[CA_FAILEDMOVES] < tries && npc_check_target(x + dx, y - dy)) {
                cn->data[CA_FAILEDMOVES]++;
                cn->goto_x = x + dx;
                cn->goto_y = y - dy;
                return 0;
            }
            if (cn->data[CA_FAILEDMOVES] < tries && npc_check_target(x - dx, y - dy)) {
                cn->data[CA_FAILEDMOVES]++;
                cn->goto_x = x - dx;
                cn->goto_y = y - dy;
                return 0;
            }
        }
    }

    cn->data[CA_FAILEDMOVES] = 0;

    return 0;
}

static int npc_cityattack_wait(Character cn)
{
    if ((globals()->mdtime % 28800) < 20) {
        return 1;
    }

    return 0;
}

void CityAttackBrain::low(Character npc) const
{
    int ret = 0;

    switch (npc.data(CA_STATE)) {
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
    if (ret) {
        npc->data[CA_STATE]++;
    }
}
