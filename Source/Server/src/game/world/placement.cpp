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
 * Placing: items and characters onto a tile, onto a free tile near one,
 * moving a character elsewhere, and items into, out of and off a
 * character's hands. Character and Item methods, declared in
 * core/entity/character.h and core/entity/item.h.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"

namespace {

/* the tiles tried around a tile, in this order: the tile, the four next
   to it, the diagonals, then the ring two steps out */
struct Offset {
    int dx, dy;
};
constexpr Offset AROUND[] = {{0, 0},  {1, 0},  {-1, 0}, {0, 1}, {0, -1},  {1, 1},   {1, -1},  {-1, 1}, {-1, -1},
                             {2, -2}, {2, -1}, {2, 0},  {2, 1}, {2, 2},   {-2, -2}, {-2, -1}, {-2, 0}, {-2, 1},
                             {-2, 2}, {-1, 2}, {0, 2},  {1, 2}, {-1, -2}, {0, -2},  {1, -2}};

} // namespace

bool Item::drop_at(int x, int y) const
{
    Item nr = *this;
    int m;

    if (!SANEXY(x, y)) {
        return false;
    }
    m = XY2M(x, y);
    if (Tile(m)->ch || Tile(m)->to_ch || Tile(m)->it || (Tile(m)->flags & (MF_MOVEBLOCK | MF_DEATHTRAP)) ||
        Tile(m)->fsprite) {
        return false;
    }

    Tile(m)->it = nr.nr();

    nr->x = (short)x;
    nr->y = (short)y;
    nr->carried = 0;

    if (nr->active) {
        if (nr->light[1]) {
            game().map.add_light(x, y, nr->light[1]);
        }
    } else {
        if (nr->light[0]) {
            game().map.add_light(x, y, nr->light[0]);
        }
    }

    return true;
}

namespace {

/* putting something on x, y, or else on the first free tile around it that
   can be reached from x, y; at(x, y) puts it onto exactly x, y if it can go
   there */
template <class At> bool place_near_spot(int x, int y, At at)
{
    if (at(x, y)) {
        return true;
    }
    for (size_t n = 1; n < sizeof(AROUND) / sizeof(AROUND[0]); n++) {
        int tx = x + AROUND[n].dx, ty = y + AROUND[n].dy;
        if (game().visibility.can_go(x, y, tx, ty) && at(tx, ty)) {
            return true;
        }
    }
    return false;
}

} // namespace

bool Item::drop_near(int x, int y) const
{
    Item it = *this;

    return place_near_spot(x, y, [it](int tx, int ty) { return it.drop_at(tx, ty); });
}

bool Character::place_at(int x, int y) const
{
    Character cn = *this;
    int m, in;

    if (x < 1 || x > MAPX - 2 || y < 1 || y > MAPY - 2) {
        return false;
    }

    m = XY2M(x, y);
    if (Tile(m)->ch || Tile(m)->to_ch || ((in = Tile(m)->it) != 0 && (Item(in)->flags & IF_MOVEBLOCK)) ||
        (Tile(m)->flags & MF_MOVEBLOCK) || (Tile(m)->flags & MF_TAVERN) || (Tile(m)->flags & MF_DEATHTRAP)) {
        return false;
    }

    cn->x = (unsigned short)x;
    cn->y = (unsigned short)y;
    cn->tox = (unsigned short)x;
    cn->toy = (unsigned short)y;

    game().map.place(cn);

    return true;
}

bool Character::place_near(int x, int y) const
{
    Character c = *this;

    return place_near_spot(x, y, [c](int tx, int ty) { return c.place_at(tx, ty); });
}

bool Character::place_near(int x, int y, int xs, int ys) const
{
    for (const Offset &o : AROUND) {
        int tx = x + o.dx, ty = y + o.dy;
        if (game().visibility.can_go(xs, ys, tx, ty) && place_at(tx, ty)) {
            return true;
        }
    }
    return false;
}

bool Character::transfer_to(int x, int y) const
{
    Character cn = *this;

    if (!cn.sane() || !SANEXY(x, y)) {
        return false;
    }

    cn->status = 0;
    cn->attack_cn = 0;
    cn->skill_nr = 0;
    cn->goto_x = 0;

    game().map.remove(cn);

    if (cn.place_near(x, y, x, y)) {
        return true;
    }
    if (cn.place_near(x + 3, y, x, y)) {
        return true;
    }
    if (cn.place_near(x - 3, y, x, y)) {
        return true;
    }
    if (cn.place_near(x, y + 3, x, y)) {
        return true;
    }
    if (cn.place_near(x, y - 3, x, y)) {
        return true;
    }

    game().map.place(cn);

    return false;
}

bool Character::take(Item it) const
{
    Character cn = *this;
    int n;

    if (!it.sane() || !cn.living()) {
        return false;
    }
    if (cn.is_building()) { // the inventory holds build markers and templates, no items
        return false;
    }
    for (n = 0; n < MAXINV; n++) {
        if (!cn->item[n]) {
            break;
        }
    }
    if (n == 40) {
        return false;
    }

    cn->item[n] = it.nr();

    it->x = 0;
    it->y = 0;
    it->carried = cn.nr();

    cn.update();

    return true;
}

bool Character::release(Item it) const
{
    Character cn = *this;
    int in = it.nr();
    int n;

    if (cn.hand().holds(it)) {
        cn.hand().clear();
    } else {
        for (n = 0; n < MAXINV; n++) {
            if (cn->item[n] == (unsigned int)in) {
                break;
            }
        }
        if (n < MAXINV) {
            cn->item[n] = 0;
        } else {
            for (n = 0; n < MAXWORN; n++) {
                if (cn->worn[n] == (unsigned int)in) {
                    break;
                }
            }
            if (n == 20) {
                return false;
            }
            cn->worn[n] = 0;
        }
    }

    it->x = 0;
    it->y = 0;
    it->carried = 0;

    cn.update();

    return true;
}

int Character::take_off(int slot) const
{
    Character cn = *this;
    int in;

    in = cn->worn[slot];
    if (!in) {
        return 0;
    }

    Item(in)->x = 0;
    Item(in)->y = 0;
    Item(in)->carried = 0;

    cn->worn[slot] = 0;

    cn.update();

    return in;
}
