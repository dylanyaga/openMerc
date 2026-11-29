/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <vector>

#include "core/server.h"
#include "game/npc/driver.h"
#include "app/game.h"

int Character::go_to(int x, int y, int flag, int x2, int y2) const
{
    Character cn = *this;
    int dir, in;
    unsigned long long prof;

    if (cn->x == x && cn->y == y && flag != 1 && flag != 3) {
        return 1;
    }

    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    if (cn->unreach > world.globals->ticker && cn->unreachx == x && cn->unreachy == y) {
        return -1;
    }

    prof = game().profiler.start();
    dir = game().pathfinder.find(cn, x, y, flag, x2, y2);
    game().profiler.stop(1, prof);

    if (dir == -1) {
        cn->unreach = world.globals->ticker + TICKS;
        cn->unreachx = x;
        cn->unreachy = y;
        return -1;
    }
    if (dir == 0) {
        return 0;
    }

    switch (dir) {
    case DX_RIGHTDOWN:
        if (cn->dir != DX_RIGHTDOWN) {
            cn.act_turn_step(DX_RIGHTDOWN);
            return 0;
        }
        cn.act_move(DX_RIGHTDOWN);
        return 0;
    case DX_RIGHTUP:
        if (cn->dir != DX_RIGHTUP) {
            cn.act_turn_step(DX_RIGHTUP);
            return 0;
        }
        cn.act_move(DX_RIGHTUP);
        return 0;
    case DX_LEFTDOWN:
        if (cn->dir != DX_LEFTDOWN) {
            cn.act_turn_step(DX_LEFTDOWN);
            return 0;
        }
        cn.act_move(DX_LEFTDOWN);
        return 0;
    case DX_LEFTUP:
        if (cn->dir != DX_LEFTUP) {
            cn.act_turn_step(DX_LEFTUP);
            return 0;
        }
        cn.act_move(DX_LEFTUP);
        return 0;
    case DX_RIGHT:
        if (cn->dir != DX_RIGHT) {
            cn.act_turn_step(DX_RIGHT);
            return 0;
        }
        if ((in = Tile((cn->x + 1) + (cn->y) * MAPX)->it) != 0 && !Item(in)->active && Item(in)->driver == IDR_DOOR) {
            cn.act_use();
            return 0;
        }
        cn.act_move(DX_RIGHT);
        return 0;
    case DX_LEFT:
        if (cn->dir != DX_LEFT) {
            cn.act_turn_step(DX_LEFT);
            return 0;
        }
        if ((in = Tile((cn->x - 1) + (cn->y) * MAPX)->it) != 0 && !Item(in)->active && Item(in)->driver == IDR_DOOR) {
            cn.act_use();
            return 0;
        }
        cn.act_move(DX_LEFT);
        return 0;
    case DX_DOWN:
        if (cn->dir != DX_DOWN) {
            cn.act_turn_step(DX_DOWN);
            return 0;
        }
        if ((in = Tile((cn->x) + (cn->y + 1) * MAPX)->it) != 0 && !Item(in)->active && Item(in)->driver == IDR_DOOR) {
            cn.act_use();
            return 0;
        }
        cn.act_move(DX_DOWN);
        return 0;
    case DX_UP:
        if (cn->dir != DX_UP) {
            cn.act_turn_step(DX_UP);
            return 0;
        }
        if ((in = Tile((cn->x) + (cn->y - 1) * MAPX)->it) != 0 && !Item(in)->active && Item(in)->driver == IDR_DOOR) {
            cn.act_use();
            return 0;
        }
        cn.act_move(DX_UP);
        return 0;
    }
    return -1;
}

int Character::go_drop(int x, int y) const
{
    Character cn = *this;
    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    // nothing to drop?
    if (!cn->citem) {
        return -1;
    }

    // drop if possible
    if (cn->x == x - 1 && cn->y == y) {
        if (cn->dir != DX_RIGHT) {
            cn.act_turn_step(DX_RIGHT);
            return 0;
        }
        //		if (Tile(m)->ch || Tile(m)->to_ch || Tile(m)->it || (Tile(m)->flags&MF_MOVEBLOCK)) return-1;
        cn.act_drop();
        return 1;
    }
    if (cn->x == x + 1 && cn->y == y) {
        if (cn->dir != DX_LEFT) {
            cn.act_turn_step(DX_LEFT);
            return 0;
        }
        //		if (Tile(m)->ch || Tile(m)->to_ch || Tile(m)->it || (Tile(m)->flags&MF_MOVEBLOCK)) return-1;
        cn.act_drop();
        return 1;
    }
    if (cn->x == x && cn->y == y - 1) {
        if (cn->dir != DX_DOWN) {
            cn.act_turn_step(DX_DOWN);
            return 0;
        }
        //		if (Tile(m)->ch || Tile(m)->to_ch || Tile(m)->it || (Tile(m)->flags&MF_MOVEBLOCK)) return-1;
        cn.act_drop();
        return 1;
    }
    if (cn->x == x && cn->y == y + 1) {
        if (cn->dir != DX_UP) {
            cn.act_turn_step(DX_UP);
            return 0;
        }
        //		if (Tile(m)->ch || Tile(m)->to_ch || Tile(m)->it || (Tile(m)->flags&MF_MOVEBLOCK)) return-1;
        cn.act_drop();
        return 1;
    }

    // we're too far away... go there:
    if (cn.go_to(x, y, 1, 0, 0) == -1) {
        return -1;
    }

    return 0;
}

int Character::pick_up_from(int x, int y) const
{
    Character cn = *this;
    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    // pickup if possible
    if (cn->x == x - 1 && cn->y == y) {
        if (cn->dir != DX_RIGHT) {
            cn.act_turn_step(DX_RIGHT);
            return 0;
        }
        cn.act_pickup();
        return 1;
    }
    if (cn->x == x + 1 && cn->y == y) {
        if (cn->dir != DX_LEFT) {
            cn.act_turn_step(DX_LEFT);
            return 0;
        }
        cn.act_pickup();
        return 1;
    }
    if (cn->x == x && cn->y == y - 1) {
        if (cn->dir != DX_DOWN) {
            cn.act_turn_step(DX_DOWN);
            return 0;
        }
        cn.act_pickup();
        return 1;
    }
    if (cn->x == x && cn->y == y + 1) {
        if (cn->dir != DX_UP) {
            cn.act_turn_step(DX_UP);
            return 0;
        }
        cn.act_pickup();
        return 1;
    }

    return -1;
}

int Character::use_at(int x, int y) const
{
    Character cn = *this;
    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    // use if possible
    if (cn->x == x - 1 && cn->y == y) {
        if (cn->dir != DX_RIGHT) {
            cn.act_turn_step(DX_RIGHT);
            return 0;
        }
        cn.act_use();
        return 1;
    }
    if (cn->x == x + 1 && cn->y == y) {
        if (cn->dir != DX_LEFT) {
            cn.act_turn_step(DX_LEFT);
            return 0;
        }
        cn.act_use();
        return 1;
    }
    if (cn->x == x && cn->y == y - 1) {
        if (cn->dir != DX_DOWN) {
            cn.act_turn_step(DX_DOWN);
            return 0;
        }
        cn.act_use();
        return 1;
    }
    if (cn->x == x && cn->y == y + 1) {
        if (cn->dir != DX_UP) {
            cn.act_turn_step(DX_UP);
            return 0;
        }
        cn.act_use();
        return 1;
    }

    return -1;
}

int Character::go_pick_up(int x, int y) const
{
    Character cn = *this;
    int ret;

    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    // already an item in hand?
    if (cn->citem) {
        return -1;
    }

    ret = cn.pick_up_from(x, y);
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

int Character::go_use(int x, int y) const
{
    Character cn = *this;
    int ret;

    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    ret = cn.use_at(x, y);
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

int Character::go_attack(Character co) const
{
    Character cn = *this;
    int ax, ay, x, y, err, tox, toy, dist1, dist2, diff;

    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    if (co->used != USE_ACTIVE || cn.sees(co) == 0 || cn == co || (co->flags & CF_BODY) || (co->flags & CF_STONED)) {
        return -1;
    }

    x = co->x;
    tox = co->tox;
    y = co->y;
    toy = co->toy;
    ax = cn->x;
    ay = cn->y;

    if ((x == ax + 1 && (y == ay + 1 || y == ay - 1)) || (x == ax - 1 && (y == ay + 1 || y == ay - 1))) {
        err = cn.go_to(x, y, 2, tox, toy);
        if (err == -1) {
            return -1;
        } else {
            return 0;
        }
    }

    // attack if possible
    if ((ax == x - 1 && ay == y) || (ax == tox - 1 && ay == toy)) {
        if (cn->dir != DX_RIGHT) {
            cn.act_turn_step(DX_RIGHT);
            return 0;
        }
        cn.act_attack();
        return 1;
    }
    if ((ax == x + 1 && ay == y) || (ax == tox + 1 && ay == toy)) {
        if (cn->dir != DX_LEFT) {
            cn.act_turn_step(DX_LEFT);
            return 0;
        }
        cn.act_attack();
        return 1;
    }
    if ((ax == x && ay == y - 1) || (ax == tox && ay == toy - 1)) {
        if (cn->dir != DX_DOWN) {
            cn.act_turn_step(DX_DOWN);
            return 0;
        }
        cn.act_attack();
        return 1;
    }
    if ((ax == x && ay == y + 1) || (ax == tox && ay == toy + 1)) {
        if (cn->dir != DX_UP) {
            cn.act_turn_step(DX_UP);
            return 0;
        }
        cn.act_attack();
        return 1;
    }

    dist1 = abs(ax - x) + abs(ay - y);
    dist2 = abs(ax - tox) + abs(ay - toy);

    diff = dist1 - dist2;

    if (dist1 > 20 && diff < 5) {
        x = tox = tox + (tox - x) * 8;
        y = toy = toy + (toy - y) * 8;
    } else if (dist1 > 10 && diff < 4) {
        x = tox = tox + (tox - x) * 5;
        y = toy = toy + (toy - y) * 5;
    } else if (dist1 > 5 && diff < 3) {
        x = tox = tox + (tox - x) * 3;
        y = toy = toy + (toy - y) * 3;
    } else if (dist1 > 3 && diff < 2) {
        x = tox = tox + (tox - x) * 2;
        y = toy = toy + (toy - y) * 2;
    } else if (dist1 > 2 && diff < 1) {
        x = tox = tox + (tox - x);
        y = toy = toy + (toy - y);
    }

    err = cn.go_to(x, y, 2, tox, toy);
    if (err == -1) {
        return -1;
    } else {
        return 0;
    }
}

int Character::go_give(Character co) const
{
    Character cn = *this;
    int ax, ay, x, y, err, tox, toy;

    if (cn->cerrno == ERR_FAILED) {
        cn->cerrno = ERR_NONE;
        return -1;
    }

    if (co->used != USE_ACTIVE || cn.sees(co) == 0 || cn == co) {
        return -1;
    }

    if (!cn->citem) {
        return 1;
    }

    x = co->x;
    tox = co->tox;
    y = co->y;
    toy = co->toy;
    ax = cn->x;
    ay = cn->y;

    if ((x == ax + 1 && (y == ay + 1 || y == ay - 1)) || (x == ax - 1 && (y == ay + 1 || y == ay - 1))) {
        err = cn.go_to(x, y, 2, tox, toy);
        if (err == -1) {
            return -1;
        } else {
            return 0;
        }
    }

    // give if possible
    if ((ax == x - 1 && ay == y) || (ax == tox - 1 && ay == toy)) {
        if (cn->dir != DX_RIGHT) {
            cn.act_turn_step(DX_RIGHT);
            return 0;
        }
        cn.act_give();
        return 0;
    }
    if ((ax == x + 1 && ay == y) || (ax == tox + 1 && ay == toy)) {
        if (cn->dir != DX_LEFT) {
            cn.act_turn_step(DX_LEFT);
            return 0;
        }
        cn.act_give();
        return 0;
    }
    if ((ax == x && ay == y - 1) || (ax == tox && ay == toy - 1)) {
        if (cn->dir != DX_DOWN) {
            cn.act_turn_step(DX_DOWN);
            return 0;
        }
        cn.act_give();
        return 0;
    }
    if ((ax == x && ay == y + 1) || (ax == tox && ay == toy + 1)) {
        if (cn->dir != DX_UP) {
            cn.act_turn_step(DX_UP);
            return 0;
        }
        cn.act_give();
        return 0;
    }

    err = cn.go_to(x, y, 2, tox, toy);
    if (err == -1) {
        return -1;
    } else {
        return 0;
    }
}

int drv_dcoor2dir(int dx, int dy)
{
    if (dx > 0 && dy > 0) {
        return DX_RIGHTDOWN;
    }
    if (dx > 0 && dy == 0) {
        return DX_RIGHT;
    }
    if (dx > 0 && dy < 0) {
        return DX_RIGHTUP;
    }
    if (dx == 0 && dy > 0) {
        return DX_DOWN;
    }
    if (dx == 0 && dy < 0) {
        return DX_UP;
    }
    if (dx < 0 && dy > 0) {
        return DX_LEFTDOWN;
    }
    if (dx < 0 && dy == 0) {
        return DX_LEFT;
    }
    if (dx < 0 && dy < 0) {
        return DX_LEFTUP;
    }

    return -1;
}

int drv_turncount(int dir1, int dir2)
{
    if (dir1 == dir2) {
        return 0;
    }
    if (dir1 == DX_UP) {
        switch (dir2) {
        case DX_DOWN:
            return 4;
        case DX_RIGHTUP:
        case DX_LEFTUP:
            return 1;
        case DX_RIGHT:
        case DX_LEFT:
            return 2;
        default:
            return 3;
        }
    }
    if (dir1 == DX_DOWN) {
        switch (dir2) {
        case DX_UP:
            return 4;
        case DX_RIGHTDOWN:
        case DX_LEFTDOWN:
            return 1;
        case DX_RIGHT:
        case DX_LEFT:
            return 2;
        default:
            return 3;
        }
    }
    if (dir1 == DX_LEFT) {
        switch (dir2) {
        case DX_RIGHT:
            return 4;
        case DX_LEFTUP:
        case DX_LEFTDOWN:
            return 1;
        case DX_UP:
        case DX_DOWN:
            return 2;
        default:
            return 3;
        }
    }
    if (dir1 == DX_RIGHT) {
        switch (dir2) {
        case DX_LEFT:
            return 4;
        case DX_RIGHTUP:
        case DX_RIGHTDOWN:
            return 1;
        case DX_UP:
        case DX_DOWN:
            return 2;
        default:
            return 3;
        }
    }
    if (dir1 == DX_LEFTUP) {
        switch (dir2) {
        case DX_RIGHTDOWN:
            return 4;
        case DX_UP:
        case DX_LEFT:
            return 1;
        case DX_RIGHTUP:
        case DX_LEFTDOWN:
            return 2;
        default:
            return 3;
        }
    }
    if (dir1 == DX_LEFTDOWN) {
        switch (dir2) {
        case DX_RIGHTUP:
            return 4;
        case DX_DOWN:
        case DX_LEFT:
            return 1;
        case DX_RIGHTDOWN:
        case DX_LEFTUP:
            return 2;
        default:
            return 3;
        }
    }
    if (dir1 == DX_RIGHTUP) {
        switch (dir2) {
        case DX_LEFTDOWN:
            return 4;
        case DX_UP:
        case DX_RIGHT:
            return 1;
        case DX_RIGHTDOWN:
        case DX_LEFTUP:
            return 2;
        default:
            return 3;
        }
    }
    if (dir1 == DX_RIGHTDOWN) {
        switch (dir2) {
        case DX_LEFTUP:
            return 4;
        case DX_DOWN:
        case DX_RIGHT:
            return 1;
        case DX_RIGHTUP:
        case DX_LEFTDOWN:
            return 2;
        default:
            return 3;
        }
    }
    return 99;
}
