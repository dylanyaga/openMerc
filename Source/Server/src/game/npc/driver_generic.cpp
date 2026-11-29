/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include "core/server.h"
#include "app/game.h"
#include "game/npc/driver.h"
#include "game/npc/npc_brain.h"
#include "app/game_log.h"

int follow_driver(int cn, int co)
{
    int m, dir, x, y;

    if (co <= 0 || co >= MAXCHARS) {
        return 0;
    }
    if (world.chars[co].tox < 5 || world.chars[co].tox > MAPX - 6 || world.chars[co].toy < 5 ||
        world.chars[co].toy > MAPY - 6) {
        return 0;
    }

    if (!(Character(cn).is_companion() && world.chars[cn].data[CHD_MASTER] == co) &&
        !Character(cn).sees(Character(co))) {
        return 0;
    }

    m = world.chars[co].tox + world.chars[co].toy * MAPX;
    dir = world.chars[co].dir;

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

    if (world.map[m].ch == (unsigned int)cn || world.map[m + 1].ch == (unsigned int)cn ||
        world.map[m - 1].ch == (unsigned int)cn || world.map[m + MAPX].ch == (unsigned int)cn ||
        world.map[m - MAPX].ch == (unsigned int)cn || world.map[m + 1 + MAPX].ch == (unsigned int)cn ||
        world.map[m + 1 - MAPX].ch == (unsigned int)cn || world.map[m - 1 + MAPX].ch == (unsigned int)cn ||
        world.map[m - 1 - MAPX].ch == (unsigned int)cn) {
        if (world.chars[cn].dir == dir) {
            world.chars[cn].misc_action = DR_IDLE;
            return 1;
        }

        world.chars[cn].misc_action = DR_TURN;
        x = world.chars[cn].x;
        y = world.chars[cn].y;

        switch (dir) {
        case DX_UP:
            world.chars[cn].misc_target1 = x;
            world.chars[cn].misc_target2 = y - 1;
            break;
        case DX_DOWN:
            world.chars[cn].misc_target1 = x;
            world.chars[cn].misc_target2 = y + 1;
            break;
        case DX_LEFT:
            world.chars[cn].misc_target1 = x - 1;
            world.chars[cn].misc_target2 = y;
            break;
        case DX_RIGHT:
            world.chars[cn].misc_target1 = x + 1;
            world.chars[cn].misc_target2 = y;
            break;
        case DX_LEFTUP:
            world.chars[cn].misc_target1 = x - 1;
            world.chars[cn].misc_target2 = y - 1;
            break;
        case DX_LEFTDOWN:
            world.chars[cn].misc_target1 = x - 1;
            world.chars[cn].misc_target2 = y + 1;
            break;
        case DX_RIGHTUP:
            world.chars[cn].misc_target1 = x + 1;
            world.chars[cn].misc_target2 = y - 1;
            break;
        case DX_RIGHTDOWN:
            world.chars[cn].misc_target1 = x + 1;
            world.chars[cn].misc_target2 = y + 1;
            break;
        default:
            world.chars[cn].misc_action = DR_IDLE;
            break;
        }
        return 1;
    }

    if (Tile(m).can_enter()) {
        m = m;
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

    world.chars[cn].goto_x = m % MAPX;
    world.chars[cn].goto_y = m / MAPX;

    return 1;
}

static void player_driver_med(Character c)
{
    int co; //,m,dir,x,y;

    if (c.data(CHD_FOLLOWSUSPEND) + TICKS * 15 > world.globals->ticker) {
        return;
    }

    if ((co = c.data(CHD_FOLLOWING)) != 0) {
        follow_driver(c.nr(), co);
    }
}

static void drv_moveto(Character c, int x, int y)
{
    int ret;

    /* why did i do that? it seems identical.
	   if (world.chars[cn].flags&(CF_PLAYER)) ret=char_moveto(cn,x,y,0,0,0);
	   else                          ret=char_moveto(cn,x,y,0,0,0); */

    ret = char_moveto(c.nr(), x, y, 0, 0, 0);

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

static void drv_dropto(Character c, int x, int y)
{
    int ret;

    ret = char_dropto(c.nr(), x, y);
    if (ret) {
        c->misc_action = DR_IDLE;
    }
    if (ret == -1) {
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

static void drv_pickupto(Character c, int x, int y)
{
    int ret;

    ret = char_pickupto(c.nr(), x, y);
    if (ret) {
        c->misc_action = DR_IDLE;
    }
    if (ret == -1) {
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

static void drv_useto(Character c, int x, int y)
{
    int ret, m, in;

    ret = char_useto(c.nr(), x, y);

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        x = y = 0;
    }

    m = x + y * MAPX;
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

    if (nr < 20) {
        if (!(in = c->worn[nr])) {
            c->last_action = ERR_FAILED;
            c->use_nr = 0;
            return;
        }
    } else {
        if (!(in = c->item[nr - 20])) {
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

static void drv_attack_char(Character c, int co)
{
    int ret;

    ret = char_attack_char(c.nr(), co);
    if (ret == -1) {
        c->attack_cn = 0;
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

static void drv_give_char(Character c, int co)
{
    int ret;

    ret = char_give_char(c.nr(), co);
    if (ret) {
        c->misc_action = DR_IDLE;
    }
    if (ret == -1) {
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

static void drv_bow(Character c)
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

static void drv_wave(Character c)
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
void Character::follow_orders() const
{
    int cn = nr();
    unsigned long long prof;

    if (!(world.chars[cn].flags & (CF_PLAYER | CF_USURP))) {
        prof = game().profiler.start();
        npc_brain(Character(cn)).high(Character(cn));
        game().profiler.stop(39, prof);
    }

    if (world.chars[cn].use_nr) {
        prof = game().profiler.start();
        drv_use(*this, world.chars[cn].use_nr);
        game().profiler.stop(38, prof);
        return;
    }
    if (world.chars[cn].skill_nr) {
        prof = game().profiler.start();
        drv_skill(*this);
        game().profiler.stop(37, prof);
        return;
    }

    if ((world.chars[cn].flags & (CF_PLAYER | CF_USURP)) && !world.chars[cn].attack_cn) {
        prof = game().profiler.start();
        player_driver_med(*this);
        game().profiler.stop(40, prof);
    }

    if (world.chars[cn].goto_x) {
        prof = game().profiler.start();
        drv_moveto(*this, world.chars[cn].goto_x, world.chars[cn].goto_y);
        game().profiler.stop(36, prof);
        return;
    }
    if (world.chars[cn].attack_cn) {
        prof = game().profiler.start();
        drv_attack_char(*this, world.chars[cn].attack_cn);
        game().profiler.stop(35, prof);
        return;
    }

    switch (world.chars[cn].misc_action) {
    case DR_IDLE:
        if (world.chars[cn].flags & (CF_PLAYER | CF_USURP)) {
            ;
        } else {
            prof = game().profiler.start();
            npc_brain(Character(cn)).low(Character(cn));
            game().profiler.stop(27, prof);
        }
        break;
    case DR_DROP:
        prof = game().profiler.start();
        drv_dropto(*this, world.chars[cn].misc_target1, world.chars[cn].misc_target2);
        game().profiler.stop(28, prof);
        break;
    case DR_PICKUP:
        prof = game().profiler.start();
        drv_pickupto(*this, world.chars[cn].misc_target1, world.chars[cn].misc_target2);
        game().profiler.stop(29, prof);
        break;
    case DR_GIVE:
        prof = game().profiler.start();
        drv_give_char(*this, world.chars[cn].misc_target1);
        game().profiler.stop(30, prof);
        break;
    case DR_USE:
        prof = game().profiler.start();
        drv_useto(*this, world.chars[cn].misc_target1, world.chars[cn].misc_target2);
        game().profiler.stop(31, prof);
        break;
    case DR_BOW:
        prof = game().profiler.start();
        drv_bow(*this);
        game().profiler.stop(32, prof);
        break;
    case DR_WAVE:
        prof = game().profiler.start();
        drv_wave(*this);
        game().profiler.stop(33, prof);
        break;
    case DR_TURN:
        prof = game().profiler.start();
        drv_turnto(*this, world.chars[cn].misc_target1, world.chars[cn].misc_target2);
        game().profiler.stop(34, prof);
        break;
    case DR_SINGLEBUILD:
        break;
    case DR_AREABUILD1:
        break;
    case DR_AREABUILD2:
        break;
    default:
        xlog("player_driver(): unknown misc_action %d", world.chars[cn].misc_action);
        world.chars[cn].misc_action = DR_IDLE;
    }
}
