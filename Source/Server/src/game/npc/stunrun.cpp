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

// data[0] to data[19] are used to remember whom we saw last turn
// data[20] contains the last one who attacked us
// data[21] timer for above
// data[22] current state
// data[23] timer for staying at home (state 0)
// data[24] timer for moving slowly

// data[29] to data[41] are safe to use:

// data[30] to data[34] contain any members of the same group who got attacked last turn
// data[35] to data[39] timer for above
// data[40] number of runs we survived

// data[50] to data[70] are safe to use:
// data[50] to data[69]: timer for seen array

int npc_stunrun_add_seen(int cn, int co)
{
    int n;

    for (n = 0; n < 20; n++) {
        if (world.chars[cn].data[n] == co) {
            world.chars[cn].data[n + 50] = world.globals->ticker;
            return 1;
        }
    }

    for (n = 0; n < 20; n++) {
        if (!world.chars[cn].data[n]) {
            break;
        }
    }
    if (n < 20) {
        world.chars[cn].data[n] = co;
        world.chars[cn].data[n + 50] = world.globals->ticker;
    }

    return 1;
}

int npc_stunrun_gotattack(int cn, int co)
{
    npc_stunrun_add_seen(cn, co);

    world.chars[cn].data[SR_ATTACKER] = co;

    return 1;
}

void npc_stunrun_add_fight(int cn, int co)
{
    int n;

    for (n = 30; n < 35; n++) {
        if (world.chars[cn].data[n] == co) {
            world.chars[cn].data[n + 5] = world.globals->ticker;
            return;
        }
    }

    for (n = 30; n < 35; n++) {
        if (!world.chars[cn].data[n]) {
            break;
        }
    }
    if (n < 35) {
        world.chars[cn].data[n] = co;
        world.chars[cn].data[n + 5] = world.globals->ticker;
    }
}

int npc_stunrun_seeattack(int cn, int cc, int co)
{
    if (Character(cn).sees(Character(co))) {
        npc_stunrun_add_seen(cn, co);
        npc_stunrun_add_fight(cn, co);
    }
    if (Character(cn).sees(Character(cc))) {
        npc_stunrun_add_seen(cn, cc);
        npc_stunrun_add_fight(cn, cc);
    }

    return 1;
}

int npc_stunrun_see(int cn, int co)
{
    if (!Character(cn).sees(Character(co))) {
        return 1; // processed it: we cannot see him, so ignore him
    }
    npc_stunrun_add_seen(cn, co);

    return 1;
}

int StunrunBrain::msg(Character npc, int type, int dat1, int dat2, int dat3, int dat4) const
{
    switch (type) {
    case NT_GOTHIT:
        return npc_stunrun_gotattack(npc.nr(), dat1);
    case NT_GOTMISS:
        return npc_stunrun_gotattack(npc.nr(), dat1);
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
        return npc_stunrun_seeattack(npc.nr(), dat1, dat2);
    case NT_SEEMISS:
        return npc_stunrun_seeattack(npc.nr(), dat1, dat2);
    case NT_GIVE:
        return 0;
    case NT_SEE:
        return npc_stunrun_see(npc.nr(), dat1);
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

int npc_check_target(int x, int y)
{
    int in, m;

    if (x < 1 || x >= MAPX) {
        return 0;
    }
    if (y < 1 || y >= MAPY) {
        return 0;
    }

    m = x + y * MAPX;

    if (((unsigned int)world.map[m].flags & (MF_MOVEBLOCK | MF_NOMONST)) || world.map[m].ch || world.map[m].to_ch ||
        ((in = world.map[m].it) && (world.items[in].flags & IF_MOVEBLOCK) && world.items[in].driver != IDR_DOOR)) {
        return 0;
    }

    return 1;
}

int npc_is_stunned(int cn)
{
    int n, in;

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) && world.items[in].temp == SK_STUN) {
            break;
        }
    }

    if (n < 20) {
        return 1;
    }

    return 0;
}

int npc_is_blessed(int cn)
{
    int n, in;

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) && world.items[in].temp == SK_BLESS) {
            break;
        }
    }

    if (n < 20) {
        return 1;
    }

    return 0;
}

struct seen {
    int co;
    int dist;
    int is_friend;
    int stun;
    int help;
};

int StunrunBrain::high(Character npc) const
{
    int n, co, maxseen = 0, m, tmp, done = 0, in;
    struct seen seen[30];
    int flee = 0;                              // should we flee?
    int help = 0;                              // should we help someone?
    int stun = 0;                              // should we stun someone?
    int up = 0, down = 0, left = 0, right = 0; // directions to move in

    npc.set_data(NPD_NOSLEEP, TICKS * 60);

    for (n = 0; n < 20; n++) {
        if ((co = npc.data(n)) && Character(co).sane()) {
            if (Character(co).data(CHD_GROUP) == npc.data(CHD_GROUP)) {
                seen[maxseen].co = co;
                seen[maxseen].dist = npc_dist(npc.nr(), co);
                seen[maxseen].is_friend = 1;
                seen[maxseen].stun = 0;
                seen[maxseen].help = (Character(co)->a_hp < Character(co)->hp[5] * 400);
                help = max(seen[maxseen].help, help);
                maxseen++;
            } else {
                seen[maxseen].co = co;
                seen[maxseen].dist = npc_dist(npc.nr(), co);
                seen[maxseen].is_friend = 0;
                if (!npc_is_stunned(co)) {
                    seen[maxseen].stun = (npc->skill[SK_STUN][5] * 12 > Character(co)->skill[SK_RESIST][5] * 10);
                } else {
                    seen[maxseen].stun = 0;
                }
                stun = max(seen[maxseen].stun, stun);
                seen[maxseen].help = 0;
                if (seen[maxseen].dist < 6) {
                    flee++; // we dont like infights, try to stay away from enemies
                }
                if (seen[maxseen].dist < 4) {
                    flee++;
                }
                if (seen[maxseen].dist < 2) {
                    flee += 2;
                    if (seen[maxseen].stun) {
                        seen[maxseen].stun += 5;
                        stun = max(seen[maxseen].stun, stun);
                    }
                }
                maxseen++;
            }
        }
    }

    for (n = 30; n < 35; n++) {
        if ((co = npc.data(n)) && Character(co).sane()) {
            for (m = 0; m < maxseen; m++) {
                if (seen[m].co == co) {
                    if (Character(co).data(CHD_GROUP) == npc.data(CHD_GROUP)) {
                        seen[m].help++;
                        help = max(seen[m].help, help);
                    } else {
                        if (seen[m].stun) {
                            seen[m].stun += 2;
                        }
                        stun = max(seen[m].stun, stun);
                    }
                    break;
                }
            }
        }
    }

    if ((co = npc.data(SR_ATTACKER)) && Character(co).sane()) {
        flee += 5; // we dont like infights, try to flee if attacked
        for (m = 0; m < maxseen; m++) {
            if (seen[m].co == co) {
                if (seen[m].stun) {
                    seen[m].stun += 5;
                } else {
                    flee += 2;
                }
                stun = max(seen[m].stun, stun);
                break;
            }
        }
        if (m == maxseen) {
            seen[maxseen].co = co;
            seen[maxseen].dist = npc_dist(npc.nr(), co);
            seen[maxseen].is_friend = 0;
            seen[maxseen].stun = (npc->skill[SK_STUN][5] * 12 > Character(co)->skill[SK_RESIST][5] * 10);
            if (seen[maxseen].stun) {
                seen[maxseen].stun += 5;
            } else {
                flee += 2;
            }
            stun = max(seen[m].stun, stun);
            seen[maxseen].help = 0;
            maxseen++;
        }
    }

    if (npc->a_mana < npc->mana[5] * 125) {
        stun -= 3;
        help -= 3;
        flee++;
    }

    //	Character(cn).speak("-- flee=%d, help=%d, stun=%d ---------", flee, help, stun);
    /* for (n=0; n<maxseen; n++) {
	        Character(cn).speak("%s: dist=%d, friend=%d, stun=%d, help=%d", world.chars[seen[n].co].reference, seen[n].dist, seen[n].is_friend, seen[n].stun, seen[n].help);
	   } */

    // reset former orders
    npc->use_nr = 0;
    npc->skill_nr = 0;
    npc->attack_cn = 0;
    npc->goto_x = 0;
    npc->goto_y = 0;
    npc->misc_action = 0;
    npc->cerrno = 0;

    if (npc->a_hp < npc->hp[5] * 666) {
        flee += 5;
    }

    if (!done && npc->a_hp < npc->hp[5] * 666) {
        done = npc_try_spell(npc.nr(), npc.nr(), SK_HEAL);
    }

    if (npc->a_end > 15000) {
        npc->mode = 1;
    } else {
        npc->mode = 0;
    }

    if (!done && flee > 1 && flee >= help && flee >= stun) {
        if (npc->a_end > 15000) {
            npc->mode = 2;
        } else {
            npc->mode = 1;
        }

        for (n = 0; n < maxseen; n++) {
            if (!seen[n].is_friend) {
                if (seen[n].dist < 6) {
                    tmp = -2000;
                } else {
                    tmp = -1000;
                }
            } else {
                tmp = 150;
            }

            co = seen[n].co;
            if (Character(co)->x > npc->x) {
                right += tmp / (Character(co)->x - npc->x);
            }
            if (Character(co)->x < npc->x) {
                left += tmp / (npc->x - Character(co)->x);
            }
            if (Character(co)->y > npc->y) {
                down += tmp / (Character(co)->y - npc->y);
            }
            if (Character(co)->y < npc->y) {
                up += tmp / (npc->y - Character(co)->y);
            }
        }

        // check if up is free space
        for (n = 1; n < 5; n++) {
            if (!npc_check_target(npc->x, npc->y - n)) {
                up -= 20;
                if (!npc_check_target(npc->x + 1, npc->y - n)) {
                    up -= 20;
                    if (!npc_check_target(npc->x - 1, npc->y - n)) {
                        up -= 10000;
                        break;
                    }
                }
            }
        }

        // check if down is free space
        for (n = 1; n < 5; n++) {
            if (!npc_check_target(npc->x, npc->y + n)) {
                down -= 20;
                if (!npc_check_target(npc->x + 1, npc->y + n)) {
                    down -= 20;
                    if (!npc_check_target(npc->x - 1, npc->y + n)) {
                        down -= 10000;
                        break;
                    }
                }
            }
        }

        // check if left is free space
        for (n = 1; n < 5; n++) {
            if (!npc_check_target(npc->x - n, npc->y)) {
                left -= 20;
                if (!npc_check_target(npc->x - n, npc->y + 1)) {
                    left -= 20;
                    if (!npc_check_target(npc->x - n, npc->y - n)) {
                        left -= 10000;
                        break;
                    }
                }
            }
        }

        // check if right is free space
        for (n = 1; n < 5; n++) {
            if (!npc_check_target(npc->x + n, npc->y)) {
                right -= 20;
                if (!npc_check_target(npc->x + n, npc->y + 1)) {
                    right -= 20;
                    if (!npc_check_target(npc->x + n, npc->y - n)) {
                        right -= 10000;
                        break;
                    }
                }
            }
        }

        if (npc->dir == DX_UP) {
            up += 20;
        }
        if (npc->dir == DX_DOWN) {
            down += 20;
        }
        if (npc->dir == DX_LEFT) {
            left += 20;
        }
        if (npc->dir == DX_RIGHT) {
            right += 20;
        }

        //Character(cn).speak("up=%d, down=%d, left=%d, right=%d", up, down, left, right);

        if (!done && up >= down && up >= left && up >= right) {
            //Character(cn).speak("Would flee up.");
            if (npc_check_target(npc->x, npc->y - 1)) {
                npc->goto_x = npc->x;
                npc->goto_y = npc->y - 1;
                done = 1;
            } else if (npc_check_target(npc->x + 1, npc->y - 1)) {
                npc->goto_x = npc->x + 1;
                npc->goto_y = npc->y - 1;
                done = 1;
            } else if (npc_check_target(npc->x - 1, npc->y - 1)) {
                npc->goto_x = npc->x - 1;
                npc->goto_y = npc->y - 1;
                done = 1;
            }
        }

        if (!done && down >= up && down >= left && down >= right) {
            //Character(cn).speak("Would flee down.");
            if (npc_check_target(npc->x, npc->y + 1)) {
                npc->goto_x = npc->x;
                npc->goto_y = npc->y + 1;
                done = 1;
            } else if (npc_check_target(npc->x + 1, npc->y + 1)) {
                npc->goto_x = npc->x + 1;
                npc->goto_y = npc->y + 1;
                done = 1;
            } else if (npc_check_target(npc->x - 1, npc->y + 1)) {
                npc->goto_x = npc->x - 1;
                npc->goto_y = npc->y + 1;
                done = 1;
            }
        }

        if (!done && left >= up && left >= down && left >= right) {
            //Character(cn).speak("Would flee left.");
            if (npc_check_target(npc->x - 1, npc->y)) {
                npc->goto_x = npc->x - 1;
                npc->goto_y = npc->y;
                done = 1;
            } else if (npc_check_target(npc->x - 1, npc->y + 1)) {
                npc->goto_x = npc->x - 1;
                npc->goto_y = npc->y + 1;
                done = 1;
            } else if (npc_check_target(npc->x - 1, npc->y - 1)) {
                npc->goto_x = npc->x - 1;
                npc->goto_y = npc->y - 1;
                done = 1;
            }
        }

        if (!done && right >= up && right >= down && right >= left) {
            //Character(cn).speak("Would flee right.");
            if (npc_check_target(npc->x + 1, npc->y)) {
                npc->goto_x = npc->x + 1;
                npc->goto_y = npc->y;
                done = 1;
            } else if (npc_check_target(npc->x + 1, npc->y + 1)) {
                npc->goto_x = npc->x + 1;
                npc->goto_y = npc->y + 1;
                done = 1;
            } else if (npc_check_target(npc->x + 1, npc->y - 1)) {
                npc->goto_x = npc->x + 1;
                npc->goto_y = npc->y - 1;
                done = 1;
            }
        }

        if (!done) {
            //Character(cn).speak("Would Panic!");
            if ((co = npc.data(SR_ATTACKER))) {
                npc->attack_cn = co;
                npc_try_spell(npc.nr(), co, SK_STUN);
                done = 1;
            }
        }
    }

    if (!done) {
        done = npc_try_spell(npc.nr(), npc.nr(), SK_BLESS);
    }
    if (!done) {
        done = npc_try_spell(npc.nr(), npc.nr(), SK_MSHIELD);
    }
    if (!done) {
        done = npc_try_spell(npc.nr(), npc.nr(), SK_PROTECT);
    }
    if (!done) {
        done = npc_try_spell(npc.nr(), npc.nr(), SK_ENHANCE);
    }

    if (!done && stun > 1 && stun >= help) {
        for (m = n = tmp = 0; n < maxseen; n++) {
            if (seen[n].stun > tmp || (seen[n].stun && seen[n].stun == tmp && seen[n].dist < seen[m].dist)) {
                tmp = seen[n].stun;
                m = n;
            }
        }
        if (tmp > 0) {
            done = npc_try_spell(npc.nr(), seen[m].co, SK_STUN);
            if (!done) {
                done = npc_try_spell(npc.nr(), seen[m].co, SK_CURSE);
            }
            npc.set_data(SR_SLOWTIME, world.globals->ticker);
        }
    }

    if (!done && help > 0) {
        for (m = n = tmp = 0; n < maxseen; n++) {
            if (seen[n].help > tmp || (seen[n].help && seen[n].help == tmp && seen[n].dist < seen[m].dist)) {
                if (!npc_is_blessed(seen[n].co) || Character(seen[n].co)->a_hp < Character(seen[n].co)->hp[5] * 400) {
                    tmp = seen[n].help;
                    m = n;
                }
            }
        }
        if (tmp > 0) {
            if (Character(seen[m].co)->a_hp < Character(seen[m].co)->hp[5] * 400) {
                done = npc_try_spell(npc.nr(), seen[m].co, SK_HEAL);
            }
            if (!done) {
                done = npc_try_spell(npc.nr(), seen[m].co, SK_BLESS);
            }
            if (!done) {
                done = npc_try_spell(npc.nr(), seen[m].co, SK_PROTECT);
            }
            if (!done) {
                done = npc_try_spell(npc.nr(), seen[m].co, SK_ENHANCE);
            }
            npc.set_data(SR_SLOWTIME, world.globals->ticker);
        }
    }

    if (!done) {
        if (npc.data(SR_STATE) == 0) // staying at home
        {
            if ((in = npc->citem)) {
                npc->citem = 0;
                Item(in)->used = USE_EMPTY;
            }
            if (npc.data(SR_HOMETIME) == 0) {
                npc.set_data(SR_HOMETIME, world.globals->ticker); // init
            }
            if (npc.data(SR_HOMETIME) + TICKS * 60 * 60 < world.globals->ticker) {
                int x, y;

                for (y = 322, tmp = 0; y <= 332 && !tmp; y++) {
                    for (x = 212; x <= 232 && !tmp; x++) {
                        if ((co = Tile::at(x, y)->ch) && Character(co).data(CHD_GROUP) != npc.data(CHD_GROUP)) {
                            tmp = 1;
                        }
                    }
                }
                if (!tmp) {
                    npc.set_data(SR_STATE, 1); // set state for moving towards entry
                }
                npc.set_data(SR_HOMETIME, world.globals->ticker);
            }
        }
        if (npc.data(SR_STATE) == 1 &&
            world.globals->ticker > npc.data(SR_SLOWTIME) + TICKS * 10) // moving towards entry
        {
            if (!npc->citem) {
                in = Item::create(IT_GROLMLABKEY).nr();
                npc->citem = in;
                Item(in)->carried = npc.nr();
            }
            if (abs(npc->x - 264) + abs(npc->y - 317) < 20) {
                npc.set_data(SR_STATE, 2);
                npc.set_data(SR_HOMETIME, world.globals->ticker);
            } else {
                if (npc_check_target(264, 317)) {
                    npc->goto_x = 264;
                    npc->goto_y = 317;
                } else if (npc_check_target(265, 318)) {
                    npc->goto_x = 265;
                    npc->goto_y = 318;
                }
                if (npc->x > 232) {
                    npc.set_data(SR_SLOWTIME, world.globals->ticker);
                } else {
                    npc.set_data(SR_SLOWTIME, 0);
                }
            }
        }
        if (npc.data(SR_STATE) == 2) // moving towards home
        {
            if (abs(npc->x - 217) + abs(npc->y - 349) < 3) {
                npc.set_data(SR_STATE, 0);
                npc.set_data(SR_HOMETIME, world.globals->ticker);
                npc->data[SR_RUNS]++;
            } else {
                npc->goto_x = 217;
                npc->goto_y = 349;
            }
        }
    }

    //	Character(cn).speak("state=%d", world.chars[cn].data[SR_STATE]);

    for (n = 0; n < 20; n++) {
        if (npc.data(n + 50) + TICKS * 2 < world.globals->ticker) {
            npc.set_data(n, 0); // erase all chars we saw
        }
    }
    for (n = 30; n < 35; n++) {
        if (npc.data(n + 5) + TICKS * 2 < world.globals->ticker) {
            npc.set_data(n, 0); // erase all fellows that got hit
        }
    }
    if (npc.data(SR_ATTACKTIME) + TICKS * 2 < world.globals->ticker) {
        npc.set_data(SR_ATTACKER, 0); // forget who hit us
    }
    return 0;
}

void StunrunBrain::low(Character) const
{
    ;
}
