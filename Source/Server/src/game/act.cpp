/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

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

#include <array>

#include "core/server.h"
#include "game/action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

namespace {

/* a direction: its step, and the status its walk starts with (8 steps
   straight, 12 diagonal) */
struct Way {
    int dir, dx, dy, walk;
};
constexpr Way WAYS[] = {{DX_UP, 0, -1, 16},      {DX_DOWN, 0, 1, 24},     {DX_LEFT, -1, 0, 32},
                        {DX_RIGHT, 1, 0, 40},    {DX_LEFTUP, -1, -1, 48}, {DX_LEFTDOWN, -1, 1, 60},
                        {DX_RIGHTUP, 1, -1, 72}, {DX_RIGHTDOWN, 1, 1, 84}};

const Way *way(int dir)
{
    for (const Way &w : WAYS) {
        if (w.dir == dir) {
            return &w;
        }
    }
    return nullptr;
}

/* turning one step towards a direction, by the way the character faces
   now (DX_RIGHT .. DX_RIGHTDOWN = 1..8): turn via another direction first,
   or the status of the last eighth of a turn; any other facing gets the
   row's last status */
struct TurnStep {
    int via, status;
};
struct TurnRow {
    TurnStep from[8];
    int other;
};
/* clang-format off */
constexpr TurnRow TURNS[9] = {
    /* (none)          */ {{}, 0},
    /* to DX_RIGHT     */ {{{0, 124}, {DX_LEFTDOWN, 0}, {DX_RIGHTUP, 0}, {DX_RIGHTDOWN, 0}, {DX_UP, 0}, {DX_DOWN, 0}, {0, 108}, {0, 124}}, 124},
    /* to DX_LEFT      */ {{{DX_RIGHTUP, 0}, {0, 116}, {DX_LEFTUP, 0}, {DX_LEFTDOWN, 0}, {0, 100}, {0, 116}, {DX_UP, 0}, {DX_DOWN, 0}}, 116},
    /* to DX_UP        */ {{{DX_RIGHTUP, 0}, {DX_LEFTUP, 0}, {0, 148}, {DX_RIGHTDOWN, 0}, {0, 132}, {DX_LEFT, 0}, {0, 148}, {DX_RIGHT, 0}}, 148},
    /* to DX_DOWN      */ {{{DX_RIGHTDOWN, 0}, {DX_LEFTDOWN, 0}, {DX_LEFTUP, 0}, {0, 156}, {DX_LEFT, 0}, {0, 140}, {DX_RIGHT, 0}, {0, 156}}, 156},
    /* to DX_LEFTUP    */ {{{DX_RIGHTUP, 0}, {0, 128}, {0, 96}, {DX_LEFTDOWN, 0}, {0, 128}, {DX_LEFT, 0}, {DX_UP, 0}, {DX_DOWN, 0}}, 128},
    /* to DX_LEFTDOWN  */ {{{DX_RIGHTDOWN, 0}, {0, 136}, {DX_LEFTUP, 0}, {0, 112}, {DX_LEFT, 0}, {0, 136}, {DX_UP, 0}, {DX_DOWN, 0}}, 136},
    /* to DX_RIGHTUP   */ {{{0, 144}, {DX_LEFTUP, 0}, {0, 104}, {DX_RIGHTDOWN, 0}, {DX_UP, 0}, {DX_DOWN, 0}, {0, 144}, {DX_RIGHT, 0}}, 144},
    /* to DX_RIGHTDOWN */ {{{0, 152}, {DX_LEFTDOWN, 0}, {DX_RIGHTUP, 0}, {0, 120}, {DX_UP, 0}, {DX_DOWN, 0}, {DX_RIGHT, 0}, {0, 152}}, 152},
};
/* clang-format on */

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

/* the last step of a walk: onto the next tile (was plr_move_up ...) */
void step(Character cn, int dx, int dy)
{
    game().map.remove(cn);
    cn->frx = cn->x;
    cn->fry = cn->y;
    cn->x += dx;
    cn->y += dy;
    cn->tox = cn->x;
    cn->toy = cn->y;
    game().map.place(cn);
    cn->cerrno = ERR_SUCCESS;
}

/* the last step of a turn (was plr_turn_up ...) */
void face(Character cn, int dir)
{
    game().map.notice_see(cn);
    cn->dir = dir;
    cn->cerrno = ERR_SUCCESS;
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

/* start misc action <what> (status2, see finish_misc) towards the tile in
   front: the four straight facings only, not off the map. Facing right,
   the edge is checked with y against MAPX, as it always was. */
void start_misc(Character cn, int what)
{
    switch (cn->dir) {
    case DX_UP:
        if (cn->y > 0) {
            cn->status = 160;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    case DX_DOWN:
        if (cn->y < MAPY - 1) {
            cn->status = 168;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    case DX_LEFT:
        if (cn->x > 0) {
            cn->status = 176;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    case DX_RIGHT:
        if (cn->y < MAPX - 1) {
            cn->status = 184;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    default:
        cn->cerrno = ERR_FAILED;
        break;
    }
}

const AttackAction attack_action(ACT_ATTACK, 0);
const AttackAction attack_surround_action(ACT_ATTACK_SURROUND, 1);
const AttackAction attack_other_action(ACT_ATTACK_OTHER, 0);
const PickupAction pickup_action;
const DropAction drop_action;
const GiveAction give_action;
const UseAction use_action;
const BowAction bow_action;
const WaveAction wave_action;
const SkillAction skill_action;

/* by code (status2) */
const Action *const actions[] = {
        &attack_action,          &pickup_action,       &drop_action, &give_action, &use_action,
        &attack_surround_action, &attack_other_action, &bow_action,  &wave_action, &skill_action};
static_assert(ACT_ATTACK == 0 && ACT_PICKUP == 1 && ACT_DROP == 2 && ACT_GIVE == 3 && ACT_USE == 4 &&
                      ACT_ATTACK_SURROUND == 5 && ACT_ATTACK_OTHER == 6 && ACT_BOW == 7 && ACT_WAVE == 8 &&
                      ACT_SKILL == 9,
              "actions[] follows the codes");

} // namespace

void Action::follow(Character) const
{}

const Action *action_by_code(int code)
{
    return code >= 0 && code < (int)ARRAYSIZE(actions) ? actions[code] : nullptr;
}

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

// -------------------------------------------------------------------
// the misc actions' ends (game/action.h): finish() runs at the last
// frame of the misc animation, chosen by status2 (finish_misc)
// -------------------------------------------------------------------

void AttackAction::finish(Character cn) const
{
    int co, x, y;

    game().map.notice_see(cn);

    x = cn->x;
    y = cn->y;

    switch (cn->dir) {
    case DX_UP:
        y--;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_RIGHT:
        x++;
        break;
    default:
        xlog("plr_attack (act.cpp): unknown dir %d for char %d", cn->dir, cn.nr());
        cn->cerrno = ERR_FAILED;
        return;
    }

    co = Tile::at(x, y)->ch;
    if (!co) {
        co = Tile::at(x, y)->to_ch;
    }
    if (!co) {
        co = cn->attack_cn;
        if (Character(co)->frx != x || Character(co)->fry != y) {
            co = 0;
        }
    }
    if (!co) {
        cn.log(2, "Your target moved away!\n");
        return;
    }

    if (cn->attack_cn == (unsigned int)co) {
        cn.attack(Character(co), surround);
    }
}

void GiveAction::finish(Character cn) const
{
    int co, x, y;

    game().map.notice_see(cn);

    if (cn.is_building() && cn->citem) { // a build marker or template in the hand, not an item
        cn->cerrno = ERR_FAILED;
        return;
    }

    x = cn->x;
    y = cn->y;

    switch (cn->dir) {
    case DX_UP:
        y--;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_RIGHT:
        x++;
        break;
    default:
        xlog("plr_give (act.cpp): Unknown dir %d for char %d", cn->dir, cn.nr());
        cn->cerrno = ERR_FAILED;
        return;
    }

    co = Tile::at(x, y)->ch;
    if (!co) {
        co = Tile::at(x, y)->to_ch;
    }
    if (!co) {
        cn.log(2, "Your target moved away!\n");
        return;
    }

    cn.give_held_to(Character(co));
    storage().transfer(cn.nr(), co);
}

void PickupAction::finish(Character cn) const
{
    int m, in, x, y, n;

    game().map.notice_see(cn);

    if (cn->citem) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (cn->dir == DX_UP && cn->y > 0) {
        m = XY2M(cn->x, cn->y) - MAPX;
        x = cn->x;
        y = cn->y - 1;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = XY2M(cn->x, cn->y) + MAPX;
        x = cn->x;
        y = cn->y + 1;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = XY2M(cn->x, cn->y) - 1;
        x = cn->x - 1;
        y = cn->y;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = XY2M(cn->x, cn->y) + 1;
        x = cn->x + 1;
        y = cn->y;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    in = Tile(m)->it;
    if (!in) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if (!(Item(in)->flags & IF_TAKE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_SUCCESS;
    cn.update();

    // support for money:
    if (Item(in)->flags & IF_MONEY) {
        cn->gold += Item(in)->value;

        cn.log(2, "You got %dG %dS\n", Item(in)->value / 100, Item(in)->value % 100);
        chlog(cn.nr(), "Took %dG %dS", Item(in)->value / 100, Item(in)->value % 100);

        Tile(m)->it = 0;

        Item(in)->used = USE_EMPTY;
        Item(in)->x = 0;
        Item(in)->y = 0;

        if (Item(in)->active) {
            if (Item(in)->light[1]) {
                game().map.add_light(x, y, -Item(in)->light[1]);
            }
        } else {
            if (Item(in)->light[0]) {
                game().map.add_light(x, y, -Item(in)->light[0]);
            }
        }
        return;
    }

    Tile(m)->it = 0;

    if (cn.is_player()) {
        for (n = 0; n < MAXINV; n++) {
            if (!cn->item[n]) {
                break;
            }
        }
        if (n < MAXINV) {
            cn->item[n] = in;
        } else {
            cn->citem = in;
        }
        chlog(cn.nr(), "Took %s", Item(in)->name);
    } else {
        cn->citem = in;
    }

    Item(in)->x = 0;
    Item(in)->y = 0;
    Item(in)->carried = cn.nr();

    if (Item(in)->active) {
        if (Item(in)->light[1]) {
            game().map.add_light(x, y, -Item(in)->light[1]);
        }
    } else {
        if (Item(in)->light[0]) {
            game().map.add_light(x, y, -Item(in)->light[0]);
        }
    }
}

void BowAction::finish(Character cn) const
{
    game().map.notice_see(cn);

    cn.log(2, "You bow deeply.\n");
    game().map.area_log(cn, Character(), cn->x, cn->y, 1, "%s bows deeply.\n", cn->reference);
    chlog(cn.nr(), "Bows");
    cn->cerrno = ERR_SUCCESS;
}

void WaveAction::finish(Character cn) const
{
    game().map.notice_see(cn);

    cn.log(2, "You wave happily.\n");
    game().map.area_log(cn, Character(), cn->x, cn->y, 1, "%s waves happily.\n", cn->reference);
    chlog(cn.nr(), "Waves");
    cn->cerrno = ERR_SUCCESS;
}

void UseAction::finish(Character cn) const
{
    int m, in;

    game().map.notice_see(cn);

    if (cn->dir == DX_UP && cn->y > 0) {
        m = XY2M(cn->x, cn->y) - MAPX;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = XY2M(cn->x, cn->y) + MAPX;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = XY2M(cn->x, cn->y) - 1;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = XY2M(cn->x, cn->y) + 1;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    in = Tile(m)->it;
    if (!in) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if (!(Item(in)->flags & (IF_USE | IF_USESPECIAL))) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    Item(in).use(cn, false); // sets cerrno
}

void SkillAction::finish(Character cn) const
{
    game().map.notice_see(cn);

    cn.use_skill(cn->skill_target2); // skill_driver sets errno
}

void DropAction::finish(Character cn) const
{
    int m, in, x, y, tmp, in2;

    game().map.notice_see(cn);

    in = cn->citem;
    if (!in) {
        return;
    }

    if (cn->dir == DX_UP && cn->y > 0) {
        m = XY2M(cn->x, cn->y) - MAPX;
        x = cn->x;
        y = cn->y - 1;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = XY2M(cn->x, cn->y) + MAPX;
        x = cn->x;
        y = cn->y + 1;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = XY2M(cn->x, cn->y) - 1;
        x = cn->x - 1;
        y = cn->y;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = XY2M(cn->x, cn->y) + 1;
        x = cn->x + 1;
        y = cn->y;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    if ((in2 = Tile(m)->it) != 0 && (Item(in2)->flags & IF_STEPACTION)) {
        Item(in2).step_on(cn);
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (Tile(m)->ch || Tile(m)->to_ch || Tile(m)->it || (Tile(m)->flags & MF_MOVEBLOCK)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->citem = 0;

    cn->cerrno = ERR_SUCCESS;
    cn.update();

    if (in & 0x80000000) {
        tmp = in & 0x7FFFFFFF;
        in = Item::create(IT_BLANK).nr(); // blank template
        if (!in) {
            cn->cerrno = ERR_FAILED;
            return;
        }
        Item(in)->flags |= IF_TAKE | IF_LOOK | IF_MONEY;
        Item(in)->value = tmp;
        copy_text(Item(in)->reference, "some money");
        if (tmp > 999999) {
            copy_text(Item(in)->description, "A huge pile of gold coins");
            Item(in)->sprite[0] = 121;
        } else if (tmp > 99999) {
            copy_text(Item(in)->description, "A very large pile of gold coins");
            Item(in)->sprite[0] = 120;
        } else if (tmp > 9999) {
            copy_text(Item(in)->description, "A large pile of gold coins");
            Item(in)->sprite[0] = 41;
        } else if (tmp > 999) {
            copy_text(Item(in)->description, "A small pile of gold coins");
            Item(in)->sprite[0] = 40;
        } else if (tmp > 99) {
            copy_text(Item(in)->description, "Some gold coins");
            Item(in)->sprite[0] = 39;
        } else if (tmp > 9) {
            copy_text(Item(in)->description, "A pile of silver coins");
            Item(in)->sprite[0] = 38;
        } else if (tmp > 2) {
            copy_text(Item(in)->description, "A few silver coins");
            Item(in)->sprite[0] = 37;
        } else if (tmp == 2) {
            copy_text(Item(in)->description, "A couple of silver coins");
            Item(in)->sprite[0] = 37;
        } else if (tmp == 1) {
            copy_text(Item(in)->description, "A lonely silver coin");
            Item(in)->sprite[0] = 37;
        }

        chlog(cn.nr(), "Dropped %dG %dS", tmp / 100, tmp % 100);
    } else {
        if (!Item(in).may_give()) {
            cn.log(0, "You are not allowed to do that!\n");
            cn->citem = in;
            cn->cerrno = ERR_FAILED;
            return;
        }
        chlog(cn.nr(), "Dropped %s", Item(in)->name);
    }

    Tile(m)->it = in;

    Item(in)->x = (short)x;
    Item(in)->y = (short)y;
    Item(in)->carried = 0;

    if (Item(in)->active) {
        if (Item(in)->light[1]) {
            game().map.add_light(x, y, Item(in)->light[1]);
        }
    } else {
        if (Item(in)->light[0]) {
            game().map.add_light(x, y, Item(in)->light[0]);
        }
    }
}

static void finish_misc(Character cn)
{
    if (const Action *a = action_by_code(cn->status2)) {
        a->finish(cn);
    } else {
        xlog("plr_misc (act.cpp): unknown status2 %d for char %d", cn->status2, cn.nr());
        cn->cerrno = ERR_FAILED;
    }
}

// -------------------
// interface functions
// -------------------

void Character::act_move(int dir) const
{
    Character cn = *this;
    const Way *w = way(dir);

    cn->cerrno = ERR_NONE;

    if (!w) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if ((w->dx < 0 && cn->x < 1) || (w->dx > 0 && cn->x >= MAPX - 2)) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if ((w->dy < 0 && cn->y < 1) || (w->dy > 0 && cn->y >= MAPY - 2)) {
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
    if (w->dx && w->dy) { /* a diagonal step needs both tiles beside it free */
        if (!Tile(m + w->dy * MAPX).can_enter()) {
            cn->cerrno = ERR_FAILED;
            return;
        }
        if (!Tile(m + w->dx).can_enter()) {
            cn->cerrno = ERR_FAILED;
            return;
        }
    }
    if (!reserve(Tile(m + w->dx + w->dy * MAPX), cn)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->status = w->walk;

    cn->tox = cn->x + w->dx;
    cn->toy = cn->y + w->dy;
}

void Character::act_turn_step(int dir) const
{
    Character cn = *this;
    const TurnRow &row = TURNS[dir];

    cn->cerrno = ERR_NONE;

    int now = cn->dir;
    if (now >= DX_RIGHT && now <= DX_RIGHTDOWN && row.from[now - 1].via) {
        cn.act_turn_step(row.from[now - 1].via);
    } else if (now >= DX_RIGHT && now <= DX_RIGHTDOWN) {
        cn->status = row.from[now - 1].status;
    } else {
        cn->status = row.other; // any insane facing
    }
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

void AttackAction::start(Character cn) const
{
    start_misc(cn, code);
}

void GiveAction::start(Character cn) const
{
    if (cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    start_misc(cn, ACT_GIVE);
}

void Character::act_give() const
{
    give_action.start(*this);
}

void BowAction::start(Character cn) const
{
    if (cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    start_misc(cn, ACT_BOW);
}

void Character::act_bow() const
{
    bow_action.start(*this);
}

void WaveAction::start(Character cn) const
{
    if (cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    start_misc(cn, ACT_WAVE);
}

void Character::act_wave() const
{
    wave_action.start(*this);
}

void SkillAction::start(Character cn) const
{
    if (cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    switch (cn->dir) {
    case DX_UP:
        cn->status = 160;
        cn->status2 = ACT_SKILL;
        return;
    case DX_DOWN:
        cn->status = 168;
        cn->status2 = ACT_SKILL;
        return;
    case DX_LEFT:
        cn->status = 176;
        cn->status2 = ACT_SKILL;
        return;
    case DX_RIGHT:
        cn->status = 184;
        cn->status2 = ACT_SKILL;
        return;
    }
    cn->cerrno = ERR_FAILED;
}

void Character::act_skill() const
{
    skill_action.start(*this);
}

void PickupAction::start(Character cn) const
{
    if (cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    if (!cn.can_flee() || cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    start_misc(cn, ACT_PICKUP);
}

void Character::act_pickup() const
{
    pickup_action.start(*this);
}

void UseAction::start(Character cn) const
{
    cn->cerrno = ERR_NONE;

    if (!cn.can_flee() || cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    start_misc(cn, ACT_USE);
}

void Character::act_use() const
{
    use_action.start(*this);
}

void DropAction::start(Character cn) const
{
    cn->cerrno = ERR_NONE;

    if (!cn.can_flee() || cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    start_misc(cn, ACT_DROP);
}

void Character::act_drop() const
{
    drop_action.start(*this);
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

/* the animations: a character's status is the frame it shows. 0-7 is
   idle (by direction, every tick); every other frame belongs to one
   Motion (walking, turning, a misc action such as an attack, by
   direction): on each tick speedo() allows, the character moves to the
   next frame; on the last one it goes back to the restart frame, the
   motion ends (a step onto the next tile, the new facing, or
   finish_misc()) and it thinks of what to do next. */
struct Motion {
    short first, last, restart;                 /* its frames */
    void (*end)(Character cn, const Motion &m); /* at the last frame */
    signed char dx, dy;                         /* walking: the step */
    unsigned char dir;                          /* turning: the new facing (DX_) */
};

static void end_walk(Character cn, const Motion &m)
{
    step(cn, m.dx, m.dy);
}
static void end_turn(Character cn, const Motion &m)
{
    face(cn, m.dir);
}
static void finish_misc(Character cn);
static void end_misc(Character cn, const Motion &)
{
    finish_misc(cn);
}

static constexpr Motion motions[] = {
        {16, 23, 16, end_walk, 0, -1, 0},        /* walk up */
        {24, 31, 24, end_walk, 0, 1, 0},         /* walk down */
        {32, 39, 32, end_walk, -1, 0, 0},        /* walk left */
        {40, 47, 40, end_walk, 1, 0, 0},         /* walk right */
        {48, 59, 48, end_walk, -1, -1, 0},       /* walk left-up */
        {60, 71, 60, end_walk, -1, 1, 0},        /* walk left-down */
        {72, 83, 72, end_walk, 1, -1, 0},        /* walk right-up */
        {84, 95, 84, end_walk, 1, 1, 0},         /* walk right-down */
        {96, 99, 96, end_turn, 0, 0, DX_LEFTUP}, /* a turn, ending facing left-up */
        /* (legacy: restarts at 96, the first frame of another turn) */
        {100, 103, 96, end_turn, 0, 0, DX_LEFT},       /* a turn, ending facing left */
        {104, 107, 104, end_turn, 0, 0, DX_RIGHTUP},   /* a turn, ending facing right-up */
        {108, 111, 108, end_turn, 0, 0, DX_RIGHT},     /* a turn, ending facing right */
        {112, 115, 112, end_turn, 0, 0, DX_LEFTDOWN},  /* a turn, ending facing left-down */
        {116, 119, 116, end_turn, 0, 0, DX_LEFT},      /* a turn, ending facing left */
        {120, 123, 120, end_turn, 0, 0, DX_RIGHTDOWN}, /* a turn, ending facing right-down */
        {124, 127, 124, end_turn, 0, 0, DX_RIGHT},     /* a turn, ending facing right */
        {128, 131, 128, end_turn, 0, 0, DX_LEFTUP},    /* a turn, ending facing left-up */
        {132, 135, 132, end_turn, 0, 0, DX_UP},        /* a turn, ending facing up */
        {136, 139, 136, end_turn, 0, 0, DX_LEFTDOWN},  /* a turn, ending facing left-down */
        {140, 143, 140, end_turn, 0, 0, DX_DOWN},      /* a turn, ending facing down */
        {144, 147, 144, end_turn, 0, 0, DX_RIGHTUP},   /* a turn, ending facing right-up */
        {148, 151, 148, end_turn, 0, 0, DX_UP},        /* a turn, ending facing up */
        {152, 155, 152, end_turn, 0, 0, DX_RIGHTDOWN}, /* a turn, ending facing right-down */
        {156, 159, 156, end_turn, 0, 0, DX_DOWN},      /* a turn, ending facing down */
        {160, 167, 160, end_misc, 0, 0, 0},            /* misc up */
        {168, 175, 168, end_misc, 0, 0, 0},            /* misc down */
        {176, 183, 176, end_misc, 0, 0, 0},            /* misc left */
        {184, 191, 184, end_misc, 0, 0, 0},            /* misc right */
};

/* the frames there are: idle 0-7, the motions 16-191 */
static constexpr int MAXFRAME = 192;

/* the Motion of each frame (nullptr: idle or none) */
static constexpr auto motion_at = [] {
    std::array<const Motion *, MAXFRAME> at{};
    for (const Motion &m : motions) {
        for (int f = m.first; f <= m.last; f++) {
            at[f] = &m;
        }
    }
    return at;
}();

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
    const Motion *m = cn->status >= 0 && cn->status < MAXFRAME ? motion_at[cn->status] : nullptr;
    if (!m) {
        xlog("plr_act (act.cpp): Unknown character status %d for char %d", cn->status, cn.nr());
        cn->status = 0;
        return;
    }
    if (!speedo(cn)) {
        return;
    }
    if (cn->status != m->last) {
        cn->status++;
        return;
    }
    cn->status = m->restart;
    m->end(cn, *m);
    think(cn);
}
