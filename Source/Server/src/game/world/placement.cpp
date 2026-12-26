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
#include "app/game_log.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/effects/effect_kind.h"
#include "Common/spell_visuals.h"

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

    nr.shine(1);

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

void Item::shine(int sign) const
{
    if (light_now() && rec().x > 0) {
        game().map.add_light(rec().x, rec().y, sign * light_now());
    }
}

void Item::switch_to(unsigned int ticks) const
{
    const int before = light_now();

    rec().active = ticks;
    if (light_now() != before && rec().x > 0) {
        game().map.add_light(rec().x, rec().y, light_now() - before);
    }
}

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

bool Character::place_about(int x, int y) const
{
    return place_near(x, y, x, y) || place_near(x + 3, y, x, y) || place_near(x - 3, y, x, y) ||
           place_near(x, y + 3, x, y) || place_near(x, y - 3, x, y);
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

    if (cn.place_about(x, y)) {
        return true;
    }

    game().map.place(cn);

    return false;
}

bool Character::teleport_to(int x, int y) const
{
    show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
    const bool moved = transfer_to(x, y);
    show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
    return moved;
}

Place Character::home() const
{
    return is_purple() ? TEMPLE_OF_THE_PURPLE_ONE : is_staff() ? STAFF_ROOM : TEMPLE_OF_SKUA;
}

void Character::set_temple(Place p) const
{
    rec().temple_x = (short)p.x;
    rec().temple_y = (short)p.y;
}

void Character::settle_at(Place p) const
{
    set_temple(p);
    rec().tavern_x = (short)p.x;
    rec().tavern_y = (short)p.y;
}

void Character::lose_items(bool (*goes)(Item), bool worn_too) const
{
    Character cn = *this;
    const auto lose = [cn](Item it) {
        it->used = USE_EMPTY;
        cn.log(1, "Your %s vanished.\n", it->reference);
    };

    if (Item held = cn.hand().item(); held && goes(held)) {
        cn.hand().clear();
        lose(held);
    }
    for (auto [slot, it] : cn.inventory()) {
        if (goes(it)) {
            cn->item[slot] = 0;
            lose(it);
        }
    }
    for (auto [slot, it] : cn.worn()) {
        if (worn_too && goes(it)) {
            cn->worn[slot] = 0;
            lose(it);
        }
    }
}

bool Character::take(Item it) const
{
    Character cn = *this;
    int n;

    if (!it.sane() || !cn.living()) {
        return false;
    }
    for (n = 0; n < MAXINV; n++) {
        if (!cn->item[n]) {
            break;
        }
    }
    if (n == MAXINV) {
        return false;
    }

    cn->item[n] = it.nr();

    it->x = 0;
    it->y = 0;
    it->carried = cn.nr();

    cn.update();

    return true;
}

bool Character::receive(Item it) const
{
    Character cn = *this;

    if (!it.sane()) {
        return false;
    }
    if (cn.take(it)) {
        return true;
    }
    if (cn.living() && cn.hand().empty()) {
        cn.hand().hold(it);
        it->x = it->y = 0;
        it->carried = cn.nr();
        cn.update();
        return true;
    }
    if (it.drop_near(cn->x, cn->y)) {
        cn.log(0, "Your backpack is full: the %s lies beside you.\n", it->reference);
        chlog(cn.nr(), "No room for %s: put on the ground", it->name);
        return true;
    }
    it->used = USE_EMPTY;
    return false;
}

bool Character::keeps(Item it) const
{
    const auto among = [it](auto slots) {
        for (auto [slot, kept] : slots) {
            if (kept == it) {
                return true;
            }
        }
        return false;
    };

    return among(inventory()) || among(worn()) || among(spells()) || hand().holds(it) ||
           (is_player() && among(depot()));
}

bool Character::release(Item it) const
{
    const Character c = *this;
    const auto taken_out = [&] {
        if (c.hand().holds(it)) {
            c.hand().clear();
            return true;
        }
        for (auto [slot, kept] : c.inventory()) {
            if (kept == it) {
                c->item[slot] = 0;
                return true;
            }
        }
        for (auto [slot, kept] : c.worn()) {
            if (kept == it) {
                c->worn[slot] = 0;
                return true;
            }
        }
        return false;
    };

    if (!taken_out()) {
        return false;
    }
    it->x = 0;
    it->y = 0;
    it->carried = 0;
    c.update();
    return true;
}

void Character::use_up(Item it) const
{
    release(it);
    it->used = USE_EMPTY;
}
