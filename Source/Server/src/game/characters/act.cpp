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
 * Actions: a character starts one (act_move, act_turn, act_attack, ...:
 * the checks, then a status that counts the animation's steps) and the
 * tick carries it out (act(): when the status reaches its last step, the
 * move, turn or misc action happens and the character decides what to
 * do next). Character methods, declared in core/entity/character.h.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/actions/action.h"
#include "game/motions/motion.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

namespace {

/* the eight facings in order round the compass, counter-clockwise */
constexpr int COMPASS[8] = {DX_RIGHT, DX_RIGHTUP, DX_UP, DX_LEFTUP, DX_LEFT, DX_LEFTDOWN, DX_DOWN, DX_RIGHTDOWN};

/* turning around to a facing (from its opposite) goes this way first:
   the straight facings counter-clockwise, the diagonals through up or down */
/* clang-format off */
constexpr int ABOUT_TURN_VIA[9] = {
    /* (none) */ 0,
    /* to DX_RIGHT */ DX_LEFTDOWN,  /* to DX_LEFT */ DX_RIGHTUP,
    /* to DX_UP */ DX_RIGHTDOWN,    /* to DX_DOWN */ DX_LEFTUP,
    /* to DX_LEFTUP */ DX_DOWN,     /* to DX_LEFTDOWN */ DX_UP,
    /* to DX_RIGHTUP */ DX_DOWN,    /* to DX_RIGHTDOWN */ DX_UP};

/* legacy: a character facing no real direction, or the target already,
   turns as if it faced this */
constexpr int ODD_FACING_TURNS_FROM[9] = {
    /* (none) */ 0,
    /* to DX_RIGHT */ DX_RIGHTDOWN, /* to DX_LEFT */ DX_LEFTDOWN,
    /* to DX_UP */ DX_RIGHTUP,      /* to DX_DOWN */ DX_RIGHTDOWN,
    /* to DX_LEFTUP */ DX_LEFT,     /* to DX_LEFTDOWN */ DX_LEFT,
    /* to DX_RIGHTUP */ DX_RIGHT,   /* to DX_RIGHTDOWN */ DX_RIGHT};
/* clang-format on */

int compass_index(int dir)
{
    for (int i = 0; i < 8; i++) {
        if (COMPASS[i] == dir) {
            return i;
        }
    }
    return -1;
}

/* the facing one eighth from now towards to, the shorter way round */
int one_eighth_toward(int now, int to)
{
    int i = compass_index(now), steps = (compass_index(to) - i + 8) % 8;
    if (steps == 4) {
        return ABOUT_TURN_VIA[to];
    }
    return COMPASS[(i + (steps < 4 ? 1 : 7)) % 8];
}

/* by speed (0 fastest) and tick cycle: whether the action moves on a step */
constexpr unsigned char SPEED[20][20] = {
        //  1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, //20
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, //19
        {1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1}, //18
        {1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1}, //17
        {1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1}, //16
        {1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1}, //15
        {1, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1}, //14
        {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0}, //13
        {0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1}, //12
        {0, 1, 0, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 0, 1}, //11
        {1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0}, //10
        {1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0}, //9
        {1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0}, //8
        {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, //7
        {0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0}, //6
        {0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0}, //5
        {0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0}, //4
        {0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}, //3
        {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}, //2
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}  //1
};

int speedo(Character cn)
{
    return SPEED[cn->speed][game().tick_counters.cycle()];
}

/* tile m as the character's next tile, if it can enter it (was plr_set_target) */
bool reserve(Tile m, Character cn)
{
    if (!m.can_enter()) {
        return false;
    }

    m->to_ch = cn.nr();

    return true;
}

} // namespace

bool Character::wears(int tmp) const
{
    Character cn = *this;

    for (auto [slot, it] : cn.worn()) {
        if (it->temp == tmp) {
            return true;
        }
    }

    return false;
}

bool Tile::can_enter() const
{
    if (rec().ch || rec().to_ch) {
        return false;
    }

    if (rec().flags & MF_MOVEBLOCK) {
        return false;
    }

    if (rec().it && (Item(rec().it)->flags & IF_MOVEBLOCK)) {
        return false;
    }

    return true;
}

// -------------------
// interface functions
// -------------------

void Character::act_move(int dir) const
{
    Character cn = *this;
    const WalkMotion *w = walk_motion(dir);

    cn->cerrno = ERR_NONE;

    if (!w) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if ((w->dx() < 0 && cn->x < 1) || (w->dx() > 0 && cn->x >= MAPX - 2)) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if ((w->dy() < 0 && cn->y < 1) || (w->dy() > 0 && cn->y >= MAPY - 2)) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if (cn->dir != dir) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (!cn.can_flee()) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    int m = XY2M(cn->x, cn->y);
    if (w->dx() && w->dy()) { /* a diagonal step needs both tiles beside it free */
        if (!Tile(m + w->dy() * MAPX).can_enter()) {
            cn->cerrno = ERR_FAILED;
            return;
        }
        if (!Tile(m + w->dx()).can_enter()) {
            cn->cerrno = ERR_FAILED;
            return;
        }
    }
    if (!reserve(Tile(m + w->dx() + w->dy() * MAPX), cn)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->status = w->first();

    cn->tox = cn->x + w->dx();
    cn->toy = cn->y + w->dy();
}

void Character::act_turn_step(int dir) const
{
    Character c = *this;
    c->cerrno = ERR_NONE;

    int now = c->dir;
    if (now < DX_RIGHT || now > DX_RIGHTDOWN || now == dir) {
        now = ODD_FACING_TURNS_FROM[dir];
    }
    if (const TurnMotion *t = turn_motion(now, dir)) {
        c->status = t->first(); /* one eighth away: turn */
    } else {
        c.act_turn_step(one_eighth_toward(now, dir)); /* first turn part of the way */
    }
}

bool Character::turn_straight() const
{
    Character c = *this;
    if (c->dir == DX_LEFTUP) {
        c.act_turn_step(DX_LEFT);
        return true;
    }
    if (c->dir == DX_LEFTDOWN) {
        c.act_turn_step(DX_DOWN);
        return true;
    }
    if (c->dir == DX_RIGHTUP) {
        c.act_turn_step(DX_UP);
        return true;
    }
    if (c->dir == DX_RIGHTDOWN) {
        c.act_turn_step(DX_RIGHT);
        return true;
    }
    return false;
}

void Character::act_turn(int dir) const
{
    Character cn = *this;

    cn->cerrno = ERR_NONE;

    if (cn->dir == dir) {
        cn->cerrno = ERR_SUCCESS;
        return;
    }

    if (dir >= DX_RIGHT && dir <= DX_RIGHTDOWN) {
        cn.act_turn_step(dir);
    } else {
        xlog("act_turn (act.cpp): unknown dir %d for char %d", dir, cn.nr());
        cn->cerrno = ERR_FAILED;
    }
}

void Character::act_attack() const
{
    Character cn = *this;
    int v;

    cn->cerrno = ERR_NONE;

    if (!cn.has(CF_SIMPLE)) {
        do {
            v = RANDOM(3);
        } while (cn->lastattack == v);
        cn->lastattack = v;
        if (v) {
            v += 4;
        }
    } else {
        v = 0;
    }

    action_by_code(v)->start(cn);
}

void Character::act_give() const
{
    action_by_code(ACT_GIVE)->start(*this);
}

void Character::act_bow() const
{
    action_by_code(ACT_BOW)->start(*this);
}

void Character::act_wave() const
{
    action_by_code(ACT_WAVE)->start(*this);
}

void Character::act_skill() const
{
    action_by_code(ACT_SKILL)->start(*this);
}

void Character::act_pickup() const
{
    action_by_code(ACT_PICKUP)->start(*this);
}

void Character::act_use() const
{
    action_by_code(ACT_USE)->start(*this);
}

void Character::act_drop() const
{
    action_by_code(ACT_DROP)->start(*this);
}

void Character::act_idle() const
{
    Character cn = *this;

    if ((globals()->ticker & 15) == (cn.nr() & 15)) {
        game().map.notice_see(cn);
    }
}

// ------------------
// end of act library
// ------------------

void Character::reset_status() const
{
    Character cn = *this;

    switch (cn->dir) {
    case DX_UP:
        cn->status = 0;
        break;
    case DX_DOWN:
        cn->status = 1;
        break;
    case DX_LEFT:
        cn->status = 2;
        break;
    case DX_RIGHT:
        cn->status = 3;
        break;
    case DX_LEFTUP:
        cn->status = 4;
        break;
    case DX_LEFTDOWN:
        cn->status = 5;
        break;
    case DX_RIGHTUP:
        cn->status = 6;
        break;
    case DX_RIGHTDOWN:
        cn->status = 7;
        break;
    default:
        xlog("plr_doact (act.cpp): illegal value for dir: %d for char %d", cn->dir, cn.nr());
        cn->dir = DX_UP;
        cn->status = 0;
        break;
    }
}

/* the character decides what to do next (its driver), with the idle
   status in case it does nothing (was plr_doact) */
static void think(Character cn)
{
    unsigned long long prof;

    // put idle value in status in case driver does nothing...
    cn.reset_status();

    if (cn.group_active()) {
        prof = game().profiler.start();
        cn.follow_orders();
        game().profiler.stop(24, prof);
    }
}

void Character::act() const
{
    Character cn = *this;

    if (cn->stunned) {
        cn.act_idle();
        return;
    }
    if (cn.has(CF_STONED)) {
        cn.act_idle();
        return;
    }

    if (cn->status >= 0 && cn->status < 8) { /* idle, by direction */
        cn.act_idle();
        think(cn);
        return;
    }
    const Motion *m = motion_at(cn->status);
    if (!m) {
        xlog("plr_act (act.cpp): Unknown character status %d for char %d", cn->status, cn.nr());
        cn->status = 0;
        return;
    }
    if (!speedo(cn)) {
        return;
    }
    if (cn->status != m->last()) {
        cn->status++;
        return;
    }
    m->end(cn);
    think(cn);
}
