/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <vector>

#include "core/server.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "game/world/direction.h"

int Character::go_to(int x, int y, int flag, int x2, int y2) const
{
    Character cn = *this;
    int dir;
    unsigned long long prof;

    if (cn->x == x && cn->y == y && flag != 1 && flag != 3) {
        return 1;
    }

    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    if (cn->unreach > globals()->ticker && cn->unreachx == x && cn->unreachy == y) {
        return -1;
    }

    prof = game().profiler.start();
    dir = game().pathfinder.find(cn, x, y, flag, x2, y2);
    game().profiler.stop(1, prof);

    if (dir == -1) {
        cn->unreach = globals()->ticker + TICKS;
        cn->unreachx = x;
        cn->unreachy = y;
        return -1;
    }
    if (dir == 0) {
        return 0;
    }

    if (!is_direction(dir)) {
        return -1;
    }
    if (cn.turn_first(dir)) {
        return 0;
    }
    if (is_straight(dir)) {
        const Step step = step_to(dir);
        const Item it(Tile::at(cn->x + step.dx, cn->y + step.dy)->it);

        if (it && !it->active && it->driver == IDR_DOOR) {
            cn.act_use();
            return 0;
        }
    }
    cn.act_move(dir);
    return 0;
}

namespace {

bool always_ready(Character)
{
    return true;
}

/* something an NPC does at a spot next to it: turn to face the spot, then
   do it (picking up, using) */
struct SpotAction {
    void (*act)(Character cn);
    /* it may start */
    bool (*ready)(Character cn) = always_ready;
    /* -1: not next to the spot (or its last try failed), 0: turning, 1: done */
    int at(Character cn, int x, int y) const;
    /* the same, walking there first: -1 failed, 0 on its way, 1 done */
    int go(Character cn, int x, int y) const;
};

int SpotAction::at(Character cn, int x, int y) const
{
    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    const int dir = direction_of(x - cn->x, y - cn->y);

    if (is_straight(dir) && abs(x - cn->x) + abs(y - cn->y) == 1) {
        if (cn.turn_first(dir)) {
            return 0;
        }
        act(cn);
        return 1;
    }

    return -1;
}

int SpotAction::go(Character cn, int x, int y) const
{
    int ret;

    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    if (!ready(cn)) {
        return -1;
    }

    ret = at(cn, x, y);
    if (ret == -1) {
        if (cn.go_to(x, y, 1, 0, 0) == -1) {
            return -1;
        } else {
            return 0;
        }
    }
    if (ret == 1) {
        return 1;
    }
    return 0;
}

const SpotAction pick_up_at{.act = [](Character cn) { cn.act_pickup(); },
                            /* picking up needs an empty hand */
                            .ready = [](Character cn) { return cn.hand().empty(); }};
const SpotAction use_at_spot{.act = [](Character cn) { cn.act_use(); }};
const SpotAction drop_at_spot{.act = [](Character cn) { cn.act_drop(); },
                              /* nothing to drop */
                              .ready = [](Character cn) { return !cn.hand().empty(); }};

} // namespace

int Character::pick_up_from(int x, int y) const
{
    return pick_up_at.at(*this, x, y);
}

int Character::use_at(int x, int y) const
{
    return use_at_spot.at(*this, x, y);
}

int Character::go_pick_up(int x, int y) const
{
    return pick_up_at.go(*this, x, y);
}

int Character::go_drop(int x, int y) const
{
    return drop_at_spot.go(*this, x, y);
}

int Character::go_use(int x, int y) const
{
    return use_at_spot.go(*this, x, y);
}

namespace {

/* the last steps to somebody: where one stands to him */
enum class Reach {
    far,     /* not beside him: go there */
    turning, /* beside him (or beside where he is going), but still turning to him */
    facing   /* now */
};

Reach reach(Character cn, Character co)
{
    for (int dir : {DX_RIGHT, DX_LEFT, DX_DOWN, DX_UP}) {
        const int x = cn->x + step_to(dir).dx, y = cn->y + step_to(dir).dy;

        if ((co->x == x && co->y == y) || (co->tox == x && co->toy == y)) {
            return cn.turn_first(dir) ? Reach::turning : Reach::facing;
        }
    }
    return Reach::far;
}

/* he stands diagonally beside one: a step to his side */
bool cornerwise(Character cn, Character co)
{
    return abs(co->x - cn->x) == 1 && abs(co->y - cn->y) == 1;
}

/* towards him, or where he is going; -1: no way */
int follow(Character cn, int x, int y, int tox, int toy)
{
    return cn.go_to(x, y, 2, tox, toy) == -1 ? -1 : 0;
}

/* somebody far off who runs away is met ahead of him: he is `farther` than so many tiles, and going there (his next
   tile) brings him less than `gain` nearer: aim so many of his steps ahead */
struct Lead {
    int farther, gain, steps;
};
constexpr Lead leads[] = {{20, 5, 8}, {10, 4, 5}, {5, 3, 3}, {3, 2, 2}, {2, 1, 1}};

} // namespace

int Character::go_attack(Character co) const
{
    Character cn = *this;

    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    if (co->used != USE_ACTIVE || cn.sees(co) == 0 || cn == co || co.is_body() || co.has(CF_STONED)) {
        return -1;
    }

    if (cornerwise(cn, co)) {
        return follow(cn, co->x, co->y, co->tox, co->toy);
    }
    switch (reach(cn, co)) {
    case Reach::turning:
        return 0;
    case Reach::facing:
        cn.act_attack();
        return 1;
    case Reach::far:
        break;
    }

    const int dist = abs(cn->x - co->x) + abs(cn->y - co->y);
    const int gained = dist - (abs(cn->x - co->tox) + abs(cn->y - co->toy));

    for (const Lead &l : leads) {
        if (dist > l.farther && gained < l.gain) {
            const int x = co->tox + (co->tox - co->x) * l.steps, y = co->toy + (co->toy - co->y) * l.steps;

            return follow(cn, x, y, x, y);
        }
    }
    return follow(cn, co->x, co->y, co->tox, co->toy);
}

int Character::go_give(Character co) const
{
    Character cn = *this;

    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    if (co->used != USE_ACTIVE || cn.sees(co) == 0 || cn == co) {
        return -1;
    }

    if (cn.hand().empty()) {
        return 1;
    }

    switch (cornerwise(cn, co) ? Reach::far : reach(cn, co)) {
    case Reach::turning:
        return 0;
    case Reach::facing:
        cn.act_give();
        return 0;
    case Reach::far:
        break;
    }
    return follow(cn, co->x, co->y, co->tox, co->toy);
}
