/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include "core/server.h"
#include "app/game.h"
#include "game/npc/driver.h"
#include "game/npc/npc_brain.h"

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

    if (!(IS_COMPANION(cn) && world.chars[cn].data[CHD_MASTER] == co) && !Character(cn).sees(Character(co))) {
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

void player_driver_med(int cn)
{
    int co; //,m,dir,x,y;

    if (world.chars[cn].data[CHD_FOLLOWSUSPEND] + TICKS * 15 > world.globals->ticker) {
        return;
    }

    if ((co = world.chars[cn].data[CHD_FOLLOWING]) != 0) {
        follow_driver(cn, co);
    }
}

void drv_moveto(int cn, int x, int y)
{
    int ret;

    /* why did i do that? it seems identical.
	   if (world.chars[cn].flags&(CF_PLAYER)) ret=char_moveto(cn,x,y,0,0,0);
	   else                          ret=char_moveto(cn,x,y,0,0,0); */

    ret = char_moveto(cn, x, y, 0, 0, 0);

    if (ret) {
        world.chars[cn].goto_x = 0;
    }
    if (ret == -1) {
        world.chars[cn].last_action = ERR_FAILED;
    } else if (ret == 1) {
        world.chars[cn].last_action = ERR_SUCCESS;
    }
}

void drv_turnto(int cn, int x, int y)
{
    int dir;

    dir = drv_dcoor2dir(x - world.chars[cn].x, y - world.chars[cn].y);
    if (dir == world.chars[cn].dir) {
        world.chars[cn].misc_action = DR_IDLE;
        world.chars[cn].last_action = ERR_SUCCESS;
    } else {
        if (dir != -1) {
            Character(cn).act_turn(dir);
        } else {
            world.chars[cn].last_action = ERR_FAILED;
        }
    }
}

void drv_dropto(int cn, int x, int y)
{
    int ret;

    ret = char_dropto(cn, x, y);
    if (ret) {
        world.chars[cn].misc_action = DR_IDLE;
    }
    if (ret == -1) {
        world.chars[cn].last_action = ERR_FAILED;
    } else if (ret == 1) {
        world.chars[cn].last_action = ERR_SUCCESS;
    }
}

void drv_pickupto(int cn, int x, int y)
{
    int ret;

    ret = char_pickupto(cn, x, y);
    if (ret) {
        world.chars[cn].misc_action = DR_IDLE;
    }
    if (ret == -1) {
        world.chars[cn].last_action = ERR_FAILED;
    } else if (ret == 1) {
        world.chars[cn].last_action = ERR_SUCCESS;
    }
}

void drv_useto(int cn, int x, int y)
{
    int ret, m, in;

    ret = char_useto(cn, x, y);

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        x = y = 0;
    }

    m = x + y * MAPX;
    in = world.map[m].it;

    if (ret && (!in || world.items[in].driver != IDR_MINEWALL)) {
        world.chars[cn].misc_action = DR_IDLE;
    }
    if (ret == -1) {
        world.chars[cn].last_action = ERR_FAILED;
    } else if (ret == 1) {
        world.chars[cn].last_action = ERR_SUCCESS;
    }
}

void drv_use(int cn, int nr)
{
    int in;

    if (nr < 20) {
        if (!(in = world.chars[cn].worn[nr])) {
            world.chars[cn].last_action = ERR_FAILED;
            world.chars[cn].use_nr = 0;
            return;
        }
    } else {
        if (!(in = world.chars[cn].item[nr - 20])) {
            world.chars[cn].last_action = ERR_FAILED;
            world.chars[cn].use_nr = 0;
            return;
        }
    }

    Item(in).use(Character(cn), true); // HACK! This should go through plr_act as well!
    if (world.chars[cn].cerrno == ERR_SUCCESS) {
        world.chars[cn].last_action = ERR_SUCCESS;
    }
    if (world.chars[cn].cerrno == ERR_FAILED) {
        world.chars[cn].last_action = ERR_FAILED;
    }

    world.chars[cn].cerrno = ERR_NONE;
    world.chars[cn].use_nr = 0;
}

void drv_attack_char(int cn, int co)
{
    int ret;

    ret = char_attack_char(cn, co);
    if (ret == -1) {
        world.chars[cn].attack_cn = 0;
        world.chars[cn].last_action = ERR_FAILED;
    } else if (ret == 1) {
        world.chars[cn].last_action = ERR_SUCCESS;
    }
}

void drv_give_char(int cn, int co)
{
    int ret;

    ret = char_give_char(cn, co);
    if (ret) {
        world.chars[cn].misc_action = DR_IDLE;
    }
    if (ret == -1) {
        world.chars[cn].last_action = ERR_FAILED;
    } else if (ret == 1) {
        world.chars[cn].last_action = ERR_SUCCESS;
    }
}

void drv_bow(int cn)
{
    if (world.chars[cn].dir == DX_LEFTUP) {
        Character(cn).act_turn_step(DX_LEFT);
        return;
    }
    if (world.chars[cn].dir == DX_LEFTDOWN) {
        Character(cn).act_turn_step(DX_DOWN);
        return;
    }
    if (world.chars[cn].dir == DX_RIGHTUP) {
        Character(cn).act_turn_step(DX_UP);
        return;
    }
    if (world.chars[cn].dir == DX_RIGHTDOWN) {
        Character(cn).act_turn_step(DX_RIGHT);
        return;
    }

    Character(cn).act_bow(); // HACK!! this should go through npc_actions.cpp like moveto!
    world.chars[cn].misc_action = DR_IDLE;
    world.chars[cn].cerrno = ERR_NONE;
    world.chars[cn].last_action = ERR_SUCCESS;
}

void drv_wave(int cn)
{
    if (world.chars[cn].dir == DX_LEFTUP) {
        Character(cn).act_turn_step(DX_LEFT);
        return;
    }
    if (world.chars[cn].dir == DX_LEFTDOWN) {
        Character(cn).act_turn_step(DX_DOWN);
        return;
    }
    if (world.chars[cn].dir == DX_RIGHTUP) {
        Character(cn).act_turn_step(DX_UP);
        return;
    }
    if (world.chars[cn].dir == DX_RIGHTDOWN) {
        Character(cn).act_turn_step(DX_RIGHT);
        return;
    }

    Character(cn).act_wave(); // HACK!! this should go through npc_actions.cpp like moveto!
    world.chars[cn].misc_action = DR_IDLE;
    world.chars[cn].cerrno = ERR_NONE;
    world.chars[cn].last_action = ERR_SUCCESS;
}

void drv_skill(int cn)
{
    if (world.chars[cn].dir == DX_LEFTUP) {
        Character(cn).act_turn_step(DX_LEFT);
        return;
    }
    if (world.chars[cn].dir == DX_LEFTDOWN) {
        Character(cn).act_turn_step(DX_DOWN);
        return;
    }
    if (world.chars[cn].dir == DX_RIGHTUP) {
        Character(cn).act_turn_step(DX_UP);
        return;
    }
    if (world.chars[cn].dir == DX_RIGHTDOWN) {
        Character(cn).act_turn_step(DX_RIGHT);
        return;
    }

    Character(cn).act_skill(); // HACK!! this should go through npc_actions.cpp like moveto!
    world.chars[cn].skill_target2 = world.chars[cn].skill_nr;
    world.chars[cn].skill_nr = 0;
    world.chars[cn].cerrno = ERR_NONE;
    world.chars[cn].last_action = ERR_SUCCESS;
}

void driver(int cn)
{
    unsigned long long prof;

    if (!(world.chars[cn].flags & (CF_PLAYER | CF_USURP))) {
        prof = game().profiler.start();
        npc_brain(Character(cn)).high(Character(cn));
        game().profiler.stop(39, prof);
    }

    if (world.chars[cn].use_nr) {
        prof = game().profiler.start();
        drv_use(cn, world.chars[cn].use_nr);
        game().profiler.stop(38, prof);
        return;
    }
    if (world.chars[cn].skill_nr) {
        prof = game().profiler.start();
        drv_skill(cn);
        game().profiler.stop(37, prof);
        return;
    }

    if ((world.chars[cn].flags & (CF_PLAYER | CF_USURP)) && !world.chars[cn].attack_cn) {
        prof = game().profiler.start();
        player_driver_med(cn);
        game().profiler.stop(40, prof);
    }

    if (world.chars[cn].goto_x) {
        prof = game().profiler.start();
        drv_moveto(cn, world.chars[cn].goto_x, world.chars[cn].goto_y);
        game().profiler.stop(36, prof);
        return;
    }
    if (world.chars[cn].attack_cn) {
        prof = game().profiler.start();
        drv_attack_char(cn, world.chars[cn].attack_cn);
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
        drv_dropto(cn, world.chars[cn].misc_target1, world.chars[cn].misc_target2);
        game().profiler.stop(28, prof);
        break;
    case DR_PICKUP:
        prof = game().profiler.start();
        drv_pickupto(cn, world.chars[cn].misc_target1, world.chars[cn].misc_target2);
        game().profiler.stop(29, prof);
        break;
    case DR_GIVE:
        prof = game().profiler.start();
        drv_give_char(cn, world.chars[cn].misc_target1);
        game().profiler.stop(30, prof);
        break;
    case DR_USE:
        prof = game().profiler.start();
        drv_useto(cn, world.chars[cn].misc_target1, world.chars[cn].misc_target2);
        game().profiler.stop(31, prof);
        break;
    case DR_BOW:
        prof = game().profiler.start();
        drv_bow(cn);
        game().profiler.stop(32, prof);
        break;
    case DR_WAVE:
        prof = game().profiler.start();
        drv_wave(cn);
        game().profiler.stop(33, prof);
        break;
    case DR_TURN:
        prof = game().profiler.start();
        drv_turnto(cn, world.chars[cn].misc_target1, world.chars[cn].misc_target2);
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

void driver_msg(int cn, int type, int dat1, int dat2, int dat3, int dat4)
{
    // call driver dependend handler here:
    // if it handles the case, we should return.
    // otherwise we use the following defaults:

    if (world.chars[cn].stunned) {
        return; // stunned players don't get messages...
    }
    if (!(world.chars[cn].flags & (CF_PLAYER | CF_USURP))) {
        if (npc_brain(Character(cn)).msg(Character(cn), type, dat1, dat2, dat3, dat4)) {
            return;
        }
    }

    switch (type) {
    case NT_GOTHIT:
    case NT_GOTMISS:
        if (!world.chars[cn].attack_cn && !world.chars[cn].data[CHD_FIGHTBACK] && // fightback
            world.chars[cn].misc_action != DR_GIVE) {
            world.chars[cn].attack_cn = dat1;
        }
        break;
    }
}
