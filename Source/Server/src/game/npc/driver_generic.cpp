/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include "core/server.h"
#include "game/action.h"
#include "app/game.h"
#include "game/npc/driver.h"
#include "game/npc/npc_brain.h"
#include "app/game_log.h"

int Character::follow_step(Character co) const
{
    Character cn = *this;
    int m, dir, x, y;

    if (co.nr() <= 0 || co.nr() >= MAXCHARS) {
        return 0;
    }
    if (co->tox < 5 || co->tox > MAPX - 6 || co->toy < 5 || co->toy > MAPY - 6) {
        return 0;
    }

    if (!(cn.is_companion() && cn->data[CHD_MASTER] == co.nr()) && !cn.sees(co)) {
        return 0;
    }

    m = XY2M(co->tox, co->toy);
    dir = co->dir;

    switch (dir) {
    case DX_UP:
        m = m + MAPX * 2;
        break;
    case DX_DOWN:
        m = m - MAPX * 2;
        break;
    case DX_LEFT:
        m = m + 2;
        break;
    case DX_RIGHT:
        m = m - 2;
        break;
    case DX_LEFTUP:
        m = m + 2 + MAPX * 2;
        break;
    case DX_LEFTDOWN:
        m = m + 2 - MAPX * 2;
        break;
    case DX_RIGHTUP:
        m = m - 2 + MAPX * 2;
        break;
    case DX_RIGHTDOWN:
        m = m - 2 - MAPX * 2;
        break;
    default:
        break;
    }

    if (Tile(m)->ch == (unsigned int)cn.nr() || Tile(m + 1)->ch == (unsigned int)cn.nr() ||
        Tile(m - 1)->ch == (unsigned int)cn.nr() || Tile(m + MAPX)->ch == (unsigned int)cn.nr() ||
        Tile(m - MAPX)->ch == (unsigned int)cn.nr() || Tile(m + 1 + MAPX)->ch == (unsigned int)cn.nr() ||
        Tile(m + 1 - MAPX)->ch == (unsigned int)cn.nr() || Tile(m - 1 + MAPX)->ch == (unsigned int)cn.nr() ||
        Tile(m - 1 - MAPX)->ch == (unsigned int)cn.nr()) {
        if (cn->dir == dir) {
            cn->misc_action = DR_IDLE;
            return 1;
        }

        cn->misc_action = DR_TURN;
        x = cn->x;
        y = cn->y;

        switch (dir) {
        case DX_UP:
            cn->misc_target1 = x;
            cn->misc_target2 = y - 1;
            break;
        case DX_DOWN:
            cn->misc_target1 = x;
            cn->misc_target2 = y + 1;
            break;
        case DX_LEFT:
            cn->misc_target1 = x - 1;
            cn->misc_target2 = y;
            break;
        case DX_RIGHT:
            cn->misc_target1 = x + 1;
            cn->misc_target2 = y;
            break;
        case DX_LEFTUP:
            cn->misc_target1 = x - 1;
            cn->misc_target2 = y - 1;
            break;
        case DX_LEFTDOWN:
            cn->misc_target1 = x - 1;
            cn->misc_target2 = y + 1;
            break;
        case DX_RIGHTUP:
            cn->misc_target1 = x + 1;
            cn->misc_target2 = y - 1;
            break;
        case DX_RIGHTDOWN:
            cn->misc_target1 = x + 1;
            cn->misc_target2 = y + 1;
            break;
        default:
            cn->misc_action = DR_IDLE;
            break;
        }
        return 1;
    }

    if (Tile(m).can_enter()) {
        /* m itself */
    } else if (Tile(m + 1).can_enter()) {
        m = m + 1;
    } else if (Tile(m - 1).can_enter()) {
        m = m - 1;
    } else if (Tile(m + MAPX).can_enter()) {
        m = m + MAPX;
    } else if (Tile(m - MAPX).can_enter()) {
        m = m - MAPX;
    } else if (Tile(m + 1 + MAPX).can_enter()) {
        m = m + 1 + MAPX;
    } else if (Tile(m + 1 - MAPX).can_enter()) {
        m = m + 1 - MAPX;
    } else if (Tile(m - 1 + MAPX).can_enter()) {
        m = m - 1 + MAPX;
    } else if (Tile(m - 1 - MAPX).can_enter()) {
        m = m - 1 - MAPX;
    } else {
        return 0;
    }

    cn->goto_x = m % MAPX;
    cn->goto_y = m / MAPX;

    return 1;
}

static void player_driver_med(Character c)
{
    int co; //,m,dir,x,y;

    if (c.data(CHD_FOLLOWSUSPEND) + seconds(15) > globals()->ticker) {
        return;
    }

    if ((co = c.data(CHD_FOLLOWING)) != 0) {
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

static void drv_turnto(Character c, int x, int y)
{
    int dir;

    dir = drv_dcoor2dir(x - c->x, y - c->y);
    if (dir == c->dir) {
        c->misc_action = DR_IDLE;
        c->last_action = ERR_SUCCESS;
    } else {
        if (dir != -1) {
            c.act_turn(dir);
        } else {
            c->last_action = ERR_FAILED;
        }
    }
}

void DropAction::follow(Character c) const
{
    int x = c->misc_target1, y = c->misc_target2;
    int ret;

    ret = c.go_drop(x, y);
    if (ret) {
        c->misc_action = DR_IDLE;
    }
    if (ret == -1) {
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

void PickupAction::follow(Character c) const
{
    int x = c->misc_target1, y = c->misc_target2;
    int ret;

    ret = c.go_pick_up(x, y);
    if (ret) {
        c->misc_action = DR_IDLE;
    }
    if (ret == -1) {
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

void UseAction::follow(Character c) const
{
    int x = c->misc_target1, y = c->misc_target2;
    int ret, m, in;

    ret = c.go_use(x, y);

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        x = y = 0;
    }

    m = XY2M(x, y);
    in = Tile(m)->it;

    if (ret && (!in || Item(in)->driver != IDR_MINEWALL)) {
        c->misc_action = DR_IDLE;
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

void GiveAction::follow(Character c) const
{
    Character co(c->misc_target1);
    int ret;

    ret = c.go_give(co);
    if (ret) {
        c->misc_action = DR_IDLE;
    }
    if (ret == -1) {
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

void BowAction::follow(Character c) const
{
    if (c->dir == DX_LEFTUP) {
        c.act_turn_step(DX_LEFT);
        return;
    }
    if (c->dir == DX_LEFTDOWN) {
        c.act_turn_step(DX_DOWN);
        return;
    }
    if (c->dir == DX_RIGHTUP) {
        c.act_turn_step(DX_UP);
        return;
    }
    if (c->dir == DX_RIGHTDOWN) {
        c.act_turn_step(DX_RIGHT);
        return;
    }

    c.act_bow(); // HACK!! this should go through npc_actions.cpp like moveto!
    c->misc_action = DR_IDLE;
    c->cerrno = ERR_NONE;
    c->last_action = ERR_SUCCESS;
}

void WaveAction::follow(Character c) const
{
    if (c->dir == DX_LEFTUP) {
        c.act_turn_step(DX_LEFT);
        return;
    }
    if (c->dir == DX_LEFTDOWN) {
        c.act_turn_step(DX_DOWN);
        return;
    }
    if (c->dir == DX_RIGHTUP) {
        c.act_turn_step(DX_UP);
        return;
    }
    if (c->dir == DX_RIGHTDOWN) {
        c.act_turn_step(DX_RIGHT);
        return;
    }

    c.act_wave(); // HACK!! this should go through npc_actions.cpp like moveto!
    c->misc_action = DR_IDLE;
    c->cerrno = ERR_NONE;
    c->last_action = ERR_SUCCESS;
}

static void drv_skill(Character c)
{
    if (c->dir == DX_LEFTUP) {
        c.act_turn_step(DX_LEFT);
        return;
    }
    if (c->dir == DX_LEFTDOWN) {
        c.act_turn_step(DX_DOWN);
        return;
    }
    if (c->dir == DX_RIGHTUP) {
        c.act_turn_step(DX_UP);
        return;
    }
    if (c->dir == DX_RIGHTDOWN) {
        c.act_turn_step(DX_RIGHT);
        return;
    }

    c.act_skill(); // HACK!! this should go through npc_actions.cpp like moveto!
    c->skill_target2 = c->skill_nr;
    c->skill_nr = 0;
    c->cerrno = ERR_NONE;
    c->last_action = ERR_SUCCESS;
}

/* start the next action from the character's orders (use, skill, follow,
   goto, attack, misc); an NPC's brain adds orders first and gets low()
   when there are none (players and usurped characters: no brain) */
/* the orders by misc_action code (DR_*), with the profiler task each
   counts as (0: none, or it times itself) */
struct Order {
    int task;
    void (*follow)(Character c);
};

static void follow_idle(Character c)
{
    unsigned long long prof;

    if (c.has(CF_PLAYER | CF_USURP)) {
        ;
    } else {
        prof = game().profiler.start();
        npc_brain(c).low(c);
        game().profiler.stop(27, prof);
    }
}
static void follow_turn(Character c)
{
    drv_turnto(c, c->misc_target1, c->misc_target2);
}
static void follow_nothing(Character)
{}
template <int code> static void follow_action(Character c)
{
    action_by_code(code)->follow(c);
}

static const Order orders[] = {
        /* DR_IDLE */ {0, follow_idle},
        /* DR_DROP */ {28, follow_action<ACT_DROP>},
        /* DR_PICKUP */ {29, follow_action<ACT_PICKUP>},
        /* DR_GIVE */ {30, follow_action<ACT_GIVE>},
        /* DR_USE */ {31, follow_action<ACT_USE>},
        /* DR_BOW */ {32, follow_action<ACT_BOW>},
        /* DR_WAVE */ {33, follow_action<ACT_WAVE>},
        /* DR_TURN */ {34, follow_turn},
        /* DR_SINGLEBUILD */ {0, follow_nothing},
        /* DR_AREABUILD1 */ {0, follow_nothing},
        /* DR_AREABUILD2 */ {0, follow_nothing},
};
static_assert(DR_IDLE == 0 && DR_DROP == 1 && DR_PICKUP == 2 && DR_GIVE == 3 && DR_USE == 4 && DR_BOW == 5 &&
                      DR_WAVE == 6 && DR_TURN == 7 && DR_SINGLEBUILD == 8 && DR_AREABUILD1 == 9 && DR_AREABUILD2 == 10,
              "orders[] follows the DR_ codes");

static const Order *order_by_code(int code)
{
    return code >= 0 && code < (int)ARRAYSIZE(orders) ? &orders[code] : nullptr;
}

void Character::follow_orders() const
{
    int cn = nr();
    unsigned long long prof;

    if (!Character(cn).has(CF_PLAYER | CF_USURP)) {
        prof = game().profiler.start();
        npc_brain(Character(cn)).high(Character(cn));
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

    if (Character(cn).has(CF_PLAYER | CF_USURP) && !Character(cn)->attack_cn) {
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
        if (o->task) {
            prof = game().profiler.start();
            o->follow(*this);
            game().profiler.stop(o->task, prof);
        } else {
            o->follow(*this);
        }
    } else {
        xlog("player_driver(): unknown misc_action %d", Character(cn)->misc_action);
        Character(cn)->misc_action = DR_IDLE;
    }
}
