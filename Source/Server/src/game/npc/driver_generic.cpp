/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/server.h"
#include "game/world/direction.h"
#include "game/actions/action.h"
#include "app/game.h"
#include "game/npc/driver.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/orders.h"
#include "app/game_log.h"

int Character::follow_step(Character co) const
{
    Character cn = *this;
    if (co.nr() <= 0 || co.nr() >= MAXCHARS) {
        return 0;
    }
    if (co->tox < 5 || co->tox > MAPX - 6 || co->toy < 5 || co->toy > MAPY - 6) {
        return 0;
    }

    if (!(cn.is_companion() && cn->npc_state.master == co.nr()) && !cn.sees(co)) {
        return 0;
    }

    /* two tiles behind him, or around that */
    static const int around[] = {0, 1, -1, MAPX, -MAPX, 1 + MAPX, 1 - MAPX, -1 + MAPX, -1 - MAPX};
    const Step step = step_to(co->dir);
    const int behind = XY2M(co->tox - 2 * step.dx, co->toy - 2 * step.dy);

    for (int off : around) {
        if (Tile(behind + off)->ch == (unsigned int)cn.nr()) { /* there: look where he looks */
            if (cn->dir == co->dir) {
                cn->misc_action = DR_IDLE;
            } else {
                cn.order_turn(co->dir);
            }
            return 1;
        }
    }

    int m = 0;

    for (int off : around) {
        if (Tile(behind + off).can_enter()) {
            m = behind + off;
            break;
        }
    }
    if (!m) {
        return 0;
    }

    cn->goto_x = m % MAPX;
    cn->goto_y = m / MAPX;

    return 1;
}

static void player_driver_med(Character c)
{
    int co; //,m,dir,x,y;

    if (c->any.follow_suspend + seconds(15) > globals()->ticker) {
        return;
    }

    if ((co = c->any.following) != 0) {
        c.follow_step(Character(co));
    }
}

static void drv_moveto(Character c, int x, int y)
{
    int ret;

    /* why did i do that? it seems identical.
	   if (Character(cn)->flags&(CF_PLAYER)) ret=Character(cn).go_to(x, y, 0, 0, 0);
	   else                          ret=Character(cn).go_to(x, y, 0, 0, 0); */

    ret = c.go_to(x, y, 0, 0, 0);

    if (ret) {
        c->goto_x = 0;
    }
    if (ret == -1) {
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

static void drv_use(Character c, int nr)
{
    int in;

    if (nr < MAXWORN) {
        if (!(in = c->worn[nr])) {
            c->last_action = ERR_FAILED;
            c->use_nr = 0;
            return;
        }
    } else {
        if (!(in = c->item[nr - MAXWORN])) {
            c->last_action = ERR_FAILED;
            c->use_nr = 0;
            return;
        }
    }

    Item(in).use(c, true); // HACK! This should go through plr_act as well!
    if (c->cerrno == ERR_SUCCESS) {
        c->last_action = ERR_SUCCESS;
    }
    if (c->cerrno == ERR_FAILED) {
        c->last_action = ERR_FAILED;
    }

    c->cerrno = ERR_NONE;
    c->use_nr = 0;
}

static void drv_attack_char(Character c, Character co)
{
    int ret;

    ret = c.go_attack(co);
    if (ret == -1) {
        c->attack_cn = 0;
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

static void drv_skill(Character c)
{
    if (c.turn_straight()) {
        return;
    }

    c.act_skill(); // HACK!! this should go through npc_actions.cpp like moveto!
    c->skill_target2 = c->skill_nr;
    c->skill_nr = 0;
    c->cerrno = ERR_NONE;
    c->last_action = ERR_SUCCESS;
}

/* start the next action from the character's orders (use, skill, follow,
   goto, attack, then its order by misc_action: game/npc/orders.h);
   an NPC's brain adds orders first and gets low() when there are none
   (players and usurped characters: no brain) */
void Character::order_turn(int dir) const
{
    Character cn = *this;

    if (!is_direction(dir)) {
        cn->misc_action = DR_IDLE;
        return;
    }
    cn->misc_action = DR_TURN;
    cn->misc_target1 = cn->x + step_to(dir).dx;
    cn->misc_target2 = cn->y + step_to(dir).dy;
}

void Character::follow_orders() const
{
    int cn = nr();
    unsigned long long prof;

    if (!Character(cn).is_played()) {
        prof = game().profiler.start();
        if (Npc npc = Character(cn).as_npc()) { /* bodies don't act: always one */
            npc_brain(npc).high(npc);
        }
        game().profiler.stop(39, prof);
    }

    if (Character(cn)->use_nr) {
        prof = game().profiler.start();
        drv_use(*this, Character(cn)->use_nr);
        game().profiler.stop(38, prof);
        return;
    }
    if (Character(cn)->skill_nr) {
        prof = game().profiler.start();
        drv_skill(*this);
        game().profiler.stop(37, prof);
        return;
    }

    if (Character(cn).is_played() && !Character(cn)->attack_cn) {
        prof = game().profiler.start();
        player_driver_med(*this);
        game().profiler.stop(40, prof);
    }

    if (Character(cn)->goto_x) {
        prof = game().profiler.start();
        drv_moveto(*this, Character(cn)->goto_x, Character(cn)->goto_y);
        game().profiler.stop(36, prof);
        return;
    }
    if (Character(cn)->attack_cn) {
        prof = game().profiler.start();
        drv_attack_char(*this, Character(Character(cn)->attack_cn));
        game().profiler.stop(35, prof);
        return;
    }

    if (const Order *o = order_by_code(Character(cn)->misc_action)) {
        o->run(*this);
    } else {
        xlog("player_driver(): unknown misc_action %d", Character(cn)->misc_action);
        Character(cn)->misc_action = DR_IDLE;
    }
}
