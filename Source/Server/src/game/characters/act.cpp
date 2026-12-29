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
#include "game/world/direction.h"
#include "Common/speed_table.h"
#include "game/actions/action.h"
#include "game/motions/motion.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

namespace {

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

/* the facing one eighth from now towards to, the shorter way round */
int one_eighth_toward(int now, int to)
{
    int i = compass_index(now), steps = (compass_index(to) - i + 8) % 8;
    if (steps == 4) {
        return ABOUT_TURN_VIA[to];
    }
    return COMPASS[(i + (steps < 4 ? 1 : 7)) % 8];
}

int speedo(Character cn)
{
    return speed_step(cn->speed, game().tick_counters.cycle());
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
    if (!is_direction(now) || now == dir) {
        now = ODD_FACING_TURNS_FROM[dir];
    }
    if (const TurnMotion *t = turn_motion(now, dir)) {
        c->status = t->first(); /* one eighth away: turn */
    } else {
        c.act_turn_step(one_eighth_toward(now, dir)); /* first turn part of the way */
    }
}

bool Character::turn_first(int dir) const
{
    if (rec().dir == dir) {
        return false;
    }
    act_turn_step(dir);
    return true;
}

bool Character::turn_straight() const
{
    switch (rec().dir) {
    case DX_LEFTUP:
        return turn_first(DX_LEFT);
    case DX_LEFTDOWN:
        return turn_first(DX_DOWN);
    case DX_RIGHTUP:
        return turn_first(DX_UP);
    case DX_RIGHTDOWN:
        return turn_first(DX_RIGHT);
    default:
        return false;
    }
}

bool Character::tile_in_front(int &x, int &y) const
{
    const Step step = step_to(rec().dir);

    x = rec().x + step.dx;
    y = rec().y + step.dy;
    return is_straight(rec().dir) && SANEXY(x, y);
}

void Character::act_turn(int dir) const
{
    Character cn = *this;

    cn->cerrno = ERR_NONE;

    if (cn->dir == dir) {
        cn->cerrno = ERR_SUCCESS;
        return;
    }

    if (is_direction(dir)) {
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

void Character::walk_to(int x, int y) const
{
    const Character &c = *this;

    c->walking = 1;
    c->goto_x = x;
    c->goto_y = y;
}

void Character::stop_walking() const
{
    const Character &c = *this;

    c->walking = 0;
    c->goto_x = 0;
    c->goto_y = 0;
}

bool Character::is_walking() const
{
    return (*this)->walking;
}

void Character::drop_orders() const
{
    const Character &c = *this;

    c->use_nr = 0;
    c->skill_nr = 0;
    c->attack_cn = 0;
    c.stop_walking();
    c->misc_action = 0;
}

void Character::leave_fight() const
{
    const Character &c = *this;

    c.drop_orders();
    c->stunned = 0;
    c->retry = 0;
    c->current_enemy = 0;
    for (auto &enemy : c->enemy) {
        enemy = 0;
    }
}

void Character::reset_status() const
{
    Character cn = *this;

    if (!is_direction(cn->dir)) {
        xlog("plr_doact (act.cpp): illegal value for dir: %d for char %d", cn->dir, cn.nr());
        cn->dir = DX_UP;
    }
    cn->status = idle_status(cn->dir);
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
