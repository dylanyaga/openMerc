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
 * Where a grave can be, and making room for one (game/effects/graves.h).
 */
#include <algorithm>
#include <ranges>
#include <vector>

#include "core/server.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"
#include "game/effects/graves.h"
#include "game/items/item_data.h"

namespace {

/* with so many things in it, or fewer, a grave is nearly empty (money does not count) */
constexpr int NEARLY_EMPTY = 5;

/* the tiles where a grave may be, in the order in which they are tried (in the outer ring not the one of place_near()) */
std::vector<Tile> tiles_around(Tile at)
{
    static constexpr struct {
        int dx, dy;
    } GRAVE_TILES[] = {{0, 0},  {1, 0},  {-1, 0},  {0, 1},  {0, -1}, {1, 1},  {1, -1}, {-1, 1},  {-1, -1},
                       {2, 0},  {-2, 0}, {0, 2},   {0, -2}, {2, 1},  {2, -1}, {-2, 1}, {-2, -1}, {1, 2},
                       {1, -2}, {-1, 2}, {-1, -2}, {2, 2},  {2, -2}, {-2, 2}, {-2, -2}};
    std::vector<Tile> tiles;

    for (const auto &o : GRAVE_TILES) {
        if (SANEXY(at.x() + o.dx, at.y() + o.dy)) {
            tiles.push_back(Tile::at(at.x() + o.dx, at.y() + o.dy));
        }
    }
    return tiles;
}

/* a grave can be here once nothing lies on the tile; the dead one itself is not in the way */
bool can_bury_but_for_things(Character dead, Tile t)
{
    const auto someone_else = [dead](Character c) {
        return c && !(c == dead);
    };

    return !someone_else(t.character()) && !someone_else(t.to_character()) && !t.has(MF_MOVEBLOCK | MF_DEATHTRAP) &&
           !t->fsprite;
}

/* the grave of a monster */
struct Grave {
    Tile tile;
    Item stone;
    Character body;

    std::vector<Item> things() const
    {
        std::vector<Item> all;

        for (auto [slot, it] : body.worn()) {
            all.push_back(it);
        }
        for (auto [slot, it] : body.inventory()) {
            all.push_back(it);
        }
        if (const Item it = body.hand().item()) {
            all.push_back(it);
        }
        return all;
    }
    bool empty() const
    {
        return things().empty() && !body->gold && !body.hand().holds_money();
    }
    /* how many ticks it would still be there */
    int left() const
    {
        return std::max(0, (int)stone->max_age[0] - (int)stone->current_age[0]);
    }
};

std::vector<Grave> graves_of_monsters(Tile at)
{
    std::vector<Grave> graves;

    for (const Tile t : tiles_around(at)) {
        if (const Item stone = t.item(); stone && stone->driver == IDR_TOMB) {
            const Character body((int)TombData(stone).body());

            if (body && body.is_body() && !body->corpse.was_player) {
                graves.push_back({t, stone, body});
            }
        }
    }
    return graves;
}

/* all that is in the one, which is taken away after this, goes into the other, which has room for it (both are nearly
   empty) */
void put_together(const Grave &from, const Grave &into)
{
    const std::vector<Item> things = from.things();

    into.body->gold += from.body->gold + from.body.hand().money();
    std::ranges::fill(from.body->worn, 0);
    std::ranges::fill(from.body->item, 0);
    from.body.hand().clear();
    for (const Item it : things) {
        lay_in(into.body, it);
    }
}

} // namespace

bool lay_in(Character body, Item it)
{
    for (int slot = 0; slot < MAXINV; slot++) {
        if (!body->item[slot]) {
            body->item[slot] = (unsigned)it.nr();
            it->carried = body.nr();
            return true;
        }
    }
    return false;
}

Tile tile_for_grave(Character dead, Tile at)
{
    for (const Tile t : tiles_around(at)) {
        if (!t->it && can_bury_but_for_things(dead, t)) {
            return t;
        }
    }
    return Tile(0);
}

bool make_room_for_grave(Character dead, Tile at)
{
    std::vector<Grave> graves = graves_of_monsters(at);
    const auto helps = [dead](const Grave &g) {
        return can_bury_but_for_things(dead, g.tile);
    };

    if (const auto g = std::ranges::find_if(graves, [&](const Grave &one) { return one.empty() && helps(one); });
        g != graves.end()) {
        take_grave_away(g->stone, g->left());
        return true;
    }

    /* the one that would be gone first goes, and what is in it gets the time of the one that stays longest; not one with
       something for somebody's quest: they were told whose grave it is in */
    std::erase_if(graves, [](const Grave &g) { return g.things().size() > NEARLY_EMPTY; });
    std::ranges::stable_sort(graves, {}, &Grave::left);
    const auto from = std::ranges::find_if(graves, [&](const Grave &g) {
        return helps(g) && std::ranges::none_of(g.things(), [](Item it) { return it.is_quest_item(); });
    });

    if (from == graves.end() || graves.size() < 2) {
        return false;
    }
    const Grave &into = from == graves.end() - 1 ? graves.front() : graves.back();

    xlog("put %s's grave into %s's to make room for %s", from->body->name, into.body->name, dead->name);
    put_together(*from, into);
    take_grave_away(from->stone, from->left());
    return true;
}

void take_grave_away(Item stone, int left)
{
    if (stone.light_now()) {
        game().map.add_light(stone->x, stone->y, -stone.light_now());
    }
    Tile::at(stone->x, stone->y)->it = 0;
    stone->used = USE_EMPTY;
    make_way(Character((int)TombData(stone).body()), minutes(1), minutes(1), left);
}
