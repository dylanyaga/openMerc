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

#include "core/server.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"
#include "game/tick.h"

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
    game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);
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

} // namespace

bool Character::wears(int tmp) const
{
    Character cn = *this;
    int in, n;

    for (n = 0; n < 20; n++) {
        if ((in = cn->worn[n]) != 0 && Item(in)->temp == tmp) {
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
// the misc actions, carried out at the last step of their status
// (status2: 0 and 6 attack, 5 attack with surround hits, 1 pick up,
// 2 drop, 3 give, 4 use, 7 bow, 8 wave, 9 skill)
// -------------------------------------------------------------------

static void finish_attack(Character cn, int surround)
{
    int co, x, y;

    game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);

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

    co = world.map[x + y * MAPX].ch;
    if (!co) {
        co = world.map[x + y * MAPX].to_ch;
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

static void finish_give(Character cn)
{
    int co, x, y;

    game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);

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

    co = world.map[x + y * MAPX].ch;
    if (!co) {
        co = world.map[x + y * MAPX].to_ch;
    }
    if (!co) {
        cn.log(2, "Your target moved away!\n");
        return;
    }

    cn.give_held_to(Character(co));
    storage().transfer(cn.nr(), co);
}

static void finish_pickup(Character cn)
{
    int m, in, x, y, n;

    game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);

    if (cn->citem) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (cn->dir == DX_UP && cn->y > 0) {
        m = cn->x + cn->y * MAPX - MAPX;
        x = cn->x;
        y = cn->y - 1;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = cn->x + cn->y * MAPX + MAPX;
        x = cn->x;
        y = cn->y + 1;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = cn->x + cn->y * MAPX - 1;
        x = cn->x - 1;
        y = cn->y;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = cn->x + cn->y * MAPX + 1;
        x = cn->x + 1;
        y = cn->y;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    in = world.map[m].it;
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

        world.map[m].it = 0;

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

    world.map[m].it = 0;

    if (cn->flags & (CF_PLAYER)) {
        for (n = 0; n < 40; n++) {
            if (!cn->item[n]) {
                break;
            }
        }
        if (n < 40) {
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

static void finish_bow(Character cn)
{
    game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);

    cn.log(2, "You bow deeply.\n");
    game().map.area_log(cn, Character(), cn->x, cn->y, 1, "%s bows deeply.\n", cn->reference);
    chlog(cn.nr(), "Bows");
    cn->cerrno = ERR_SUCCESS;
}

static void finish_wave(Character cn)
{
    game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);

    cn.log(2, "You wave happily.\n");
    game().map.area_log(cn, Character(), cn->x, cn->y, 1, "%s waves happily.\n", cn->reference);
    chlog(cn.nr(), "Waves");
    cn->cerrno = ERR_SUCCESS;
}

static void finish_use(Character cn)
{
    int m, in;

    game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);

    if (cn->dir == DX_UP && cn->y > 0) {
        m = cn->x + cn->y * MAPX - MAPX;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = cn->x + cn->y * MAPX + MAPX;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = cn->x + cn->y * MAPX - 1;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = cn->x + cn->y * MAPX + 1;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    in = world.map[m].it;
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

static void finish_skill(Character cn)
{
    game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);

    skill_driver(cn.nr(), cn->skill_target2); // skill_driver sets errno
}

static void finish_drop(Character cn)
{
    int m, in, x, y, tmp, in2;

    game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);

    in = cn->citem;
    if (!in) {
        return;
    }

    if (cn->dir == DX_UP && cn->y > 0) {
        m = cn->x + cn->y * MAPX - MAPX;
        x = cn->x;
        y = cn->y - 1;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = cn->x + cn->y * MAPX + MAPX;
        x = cn->x;
        y = cn->y + 1;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = cn->x + cn->y * MAPX - 1;
        x = cn->x - 1;
        y = cn->y;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = cn->x + cn->y * MAPX + 1;
        x = cn->x + 1;
        y = cn->y;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    if ((in2 = world.map[m].it) != 0 && (Item(in2)->flags & IF_STEPACTION)) {
        Item(in2).step_on(cn);
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (world.map[m].ch || world.map[m].to_ch || world.map[m].it || (world.map[m].flags & MF_MOVEBLOCK)) {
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
        strcpy(Item(in)->reference, "some money");
        if (tmp > 999999) {
            strcpy(Item(in)->description, "A huge pile of gold coins");
            Item(in)->sprite[0] = 121;
        } else if (tmp > 99999) {
            strcpy(Item(in)->description, "A very large pile of gold coins");
            Item(in)->sprite[0] = 120;
        } else if (tmp > 9999) {
            strcpy(Item(in)->description, "A large pile of gold coins");
            Item(in)->sprite[0] = 41;
        } else if (tmp > 999) {
            strcpy(Item(in)->description, "A small pile of gold coins");
            Item(in)->sprite[0] = 40;
        } else if (tmp > 99) {
            strcpy(Item(in)->description, "Some gold coins");
            Item(in)->sprite[0] = 39;
        } else if (tmp > 9) {
            strcpy(Item(in)->description, "A pile of silver coins");
            Item(in)->sprite[0] = 38;
        } else if (tmp > 2) {
            strcpy(Item(in)->description, "A few silver coins");
            Item(in)->sprite[0] = 37;
        } else if (tmp == 2) {
            strcpy(Item(in)->description, "A couple of silver coins");
            Item(in)->sprite[0] = 37;
        } else if (tmp == 1) {
            strcpy(Item(in)->description, "A lonely silver coin");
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

    world.map[m].it = in;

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
    switch (cn->status2) {
    case 0:
        finish_attack(cn, 0);
        break;
    case 1:
        finish_pickup(cn);
        break;
    case 2:
        finish_drop(cn);
        break;
    case 3:
        finish_give(cn);
        break;
    case 4:
        finish_use(cn);
        break;
    case 5:
        finish_attack(cn, 1);
        break;
    case 6:
        finish_attack(cn, 0);
        break;
    case 7:
        finish_bow(cn);
        break;
    case 8:
        finish_wave(cn);
        break;
    case 9:
        finish_skill(cn);
        break;
    default:
        xlog("plr_misc (act.cpp): unknown status2 %d for char %d", cn->status2, cn.nr());
        cn->cerrno = ERR_FAILED;
        break;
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

    int m = cn->x + cn->y * MAPX;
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

    if (!(cn->flags & CF_SIMPLE)) {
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

    start_misc(cn, v);
}

void Character::act_give() const
{
    Character cn = *this;

    if (cn->flags & CF_SIMPLE) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    start_misc(cn, 3);
}

void Character::act_bow() const
{
    Character cn = *this;

    if (cn->flags & CF_SIMPLE) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    start_misc(cn, 7);
}

void Character::act_wave() const
{
    Character cn = *this;

    if (cn->flags & CF_SIMPLE) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    start_misc(cn, 8);
}

void Character::act_skill() const
{
    Character cn = *this;

    if (cn->flags & CF_SIMPLE) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    switch (cn->dir) {
    case DX_UP:
        cn->status = 160;
        cn->status2 = 9;
        return;
    case DX_DOWN:
        cn->status = 168;
        cn->status2 = 9;
        return;
    case DX_LEFT:
        cn->status = 176;
        cn->status2 = 9;
        return;
    case DX_RIGHT:
        cn->status = 184;
        cn->status2 = 9;
        return;
    }
    cn->cerrno = ERR_FAILED;
}

void Character::act_pickup() const
{
    Character cn = *this;

    if (cn->flags & CF_SIMPLE) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    if (!cn.can_flee() || (cn->flags & CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    start_misc(cn, 1);
}

void Character::act_use() const
{
    Character cn = *this;

    cn->cerrno = ERR_NONE;

    if (!cn.can_flee() || (cn->flags & CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    start_misc(cn, 4);
}

void Character::act_drop() const
{
    Character cn = *this;

    cn->cerrno = ERR_NONE;

    if (!cn.can_flee() || (cn->flags & CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    start_misc(cn, 2);
}

void Character::act_idle() const
{
    Character cn = *this;

    if ((world.globals->ticker & 15) == (cn.nr() & 15)) {
        game().map.area_notify(cn, Character(), cn->x, cn->y, NT_SEE, cn.nr(), 0, 0, 0);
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

    if (group_active(cn.nr())) {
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
    if (cn->flags & CF_STONED) {
        cn.act_idle();
        return;
    }

    switch (cn->status) {
    // idle up
    case 0:
        cn.act_idle();
        think(cn);
        return;
    // idle down
    case 1:
        cn.act_idle();
        think(cn);
        return;
    // idle left
    case 2:
        cn.act_idle();
        think(cn);
        return;
    // idle right
    case 3:
        cn.act_idle();
        think(cn);
        return;
    // idle left-up
    case 4:
        cn.act_idle();
        think(cn);
        return;
    // idle left-down
    case 5:
        cn.act_idle();
        think(cn);
        return;
    // idle right-up
    case 6:
        cn.act_idle();
        think(cn);
        return;
    // idle right-down
    case 7:
        cn.act_idle();
        think(cn);
        return;

    // walk up
    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 23:
        if (speedo(cn)) {
            cn->status = 16;
            step(cn, 0, -1);
            think(cn);
        }
        return;

    // walk down
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
    case 29:
    case 30:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 31:
        if (speedo(cn)) {
            cn->status = 24;
            step(cn, 0, 1);
            think(cn);
        }
        return;

    // walk left
    case 32:
    case 33:
    case 34:
    case 35:
    case 36:
    case 37:
    case 38:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 39:
        if (speedo(cn)) {
            cn->status = 32;
            step(cn, -1, 0);
            think(cn);
        }
        return;

    // walk right
    case 40:
    case 41:
    case 42:
    case 43:
    case 44:
    case 45:
    case 46:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 47:
        if (speedo(cn)) {
            cn->status = 40;
            step(cn, 1, 0);
            think(cn);
        }
        return;

    // left+up:
    case 48:
    case 49:
    case 50:
    case 51:
    case 52:
    case 53:
    case 54:
    case 55:
    case 56:
    case 57:
    case 58:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 59:
        if (speedo(cn)) {
            cn->status = 48;
            step(cn, -1, -1);
            think(cn);
        }
        return;

    // left+down
    case 60:
    case 61:
    case 62:
    case 63:
    case 64:
    case 65:
    case 66:
    case 67:
    case 68:
    case 69:
    case 70:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 71:
        if (speedo(cn)) {
            cn->status = 60;
            step(cn, -1, 1);
            think(cn);
        }
        return;

    // right+up
    case 72:
    case 73:
    case 74:
    case 75:
    case 76:
    case 77:
    case 78:
    case 79:
    case 80:
    case 81:
    case 82:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 83:
        if (speedo(cn)) {
            cn->status = 72;
            step(cn, 1, -1);
            think(cn);
        }
        return;

    // right+down
    case 84:
    case 85:
    case 86:
    case 87:
    case 88:
    case 89:
    case 90:
    case 91:
    case 92:
    case 93:
    case 94:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 95:
        if (speedo(cn)) {
            cn->status = 84;
            step(cn, 1, 1);
            think(cn);
        }
        return;

    // turn up to left-up
    case 96:
    case 97:
    case 98:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 99:
        if (speedo(cn)) {
            cn->status = 96;
            face(cn, DX_LEFTUP);
            think(cn);
        }
        return;

    // turn left-up to left
    case 100:
    case 101:
    case 102:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 103:
        if (speedo(cn)) {
            cn->status = 96;
            face(cn, DX_LEFT);
            think(cn);
        }
        return;

    // turn up to right-up
    case 104:
    case 105:
    case 106:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 107:
        if (speedo(cn)) {
            cn->status = 104;
            face(cn, DX_RIGHTUP);
            think(cn);
        }
        return;

    // turn right-up to up
    case 108:
    case 109:
    case 110:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 111:
        if (speedo(cn)) {
            cn->status = 108;
            face(cn, DX_RIGHT);
            think(cn);
        }
        return;

    // turn down to left-down
    case 112:
    case 113:
    case 114:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 115:
        if (speedo(cn)) {
            cn->status = 112;
            face(cn, DX_LEFTDOWN);
            think(cn);
        }
        return;

    // turn left-down to down
    case 116:
    case 117:
    case 118:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 119:
        if (speedo(cn)) {
            cn->status = 116;
            face(cn, DX_LEFT);
            think(cn);
        }
        return;

    // turn down to right-down
    case 120:
    case 121:
    case 122:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 123:
        if (speedo(cn)) {
            cn->status = 120;
            face(cn, DX_RIGHTDOWN);
            think(cn);
        }
        return;

    // turn right-down to right
    case 124:
    case 125:
    case 126:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 127:
        if (speedo(cn)) {
            cn->status = 124;
            face(cn, DX_RIGHT);
            think(cn);
        }
        return;

    // turn left to left-up
    case 128:
    case 129:
    case 130:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 131:
        if (speedo(cn)) {
            cn->status = 128;
            face(cn, DX_LEFTUP);
            think(cn);
        }
        return;

    // turn left-up to up
    case 132:
    case 133:
    case 134:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 135:
        if (speedo(cn)) {
            cn->status = 132;
            face(cn, DX_UP);
            think(cn);
        }
        return;

    // turn left to left-down
    case 136:
    case 137:
    case 138:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 139:
        if (speedo(cn)) {
            cn->status = 136;
            face(cn, DX_LEFTDOWN);
            think(cn);
        }
        return;

    // turn left-down to down
    case 140:
    case 141:
    case 142:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 143:
        if (speedo(cn)) {
            cn->status = 140;
            face(cn, DX_DOWN);
            think(cn);
        }
        return;

    // turn right to right-up
    case 144:
    case 145:
    case 146:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 147:
        if (speedo(cn)) {
            cn->status = 144;
            face(cn, DX_RIGHTUP);
            think(cn);
        }
        return;

    // turn right-up to right
    case 148:
    case 149:
    case 150:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 151:
        if (speedo(cn)) {
            cn->status = 148;
            face(cn, DX_UP);
            think(cn);
        }
        return;

    // turn right to right-down
    case 152:
    case 153:
    case 154:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 155:
        if (speedo(cn)) {
            cn->status = 152;
            face(cn, DX_RIGHTDOWN);
            think(cn);
        }
        return;

    // turn right-down to down
    case 156:
    case 157:
    case 158:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 159:
        if (speedo(cn)) {
            cn->status = 156;
            face(cn, DX_DOWN);
            think(cn);
        }
        return;

    // misc up
    case 160:
    case 161:
    case 162:
    case 163:
    case 164:
    case 165:
    case 166:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 167:
        if (speedo(cn)) {
            cn->status = 160;
            finish_misc(cn);
            think(cn);
        }
        return;

    // misc down
    case 168:
    case 169:
    case 170:
    case 171:
    case 172:
    case 173:
    case 174:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 175:
        if (speedo(cn)) {
            cn->status = 168;
            finish_misc(cn);
            think(cn);
        }
        return;

    // misc left
    case 176:
    case 177:
    case 178:
    case 179:
    case 180:
    case 181:
    case 182:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 183:
        if (speedo(cn)) {
            cn->status = 176;
            finish_misc(cn);
            think(cn);
        }
        return;

    // misc right
    case 184:
    case 185:
    case 186:
    case 187:
    case 188:
    case 189:
    case 190:
        if (speedo(cn)) {
            cn->status++;
        }
        return;
    case 191:
        if (speedo(cn)) {
            cn->status = 184;
            finish_misc(cn);
            think(cn);
        }
        return;

    default:
        xlog("plr_act (act.cpp): Unknown character status %d for char %d", cn->status, cn.nr());
        cn->status = 0;
        return;
    }
    /* not reached */
}
