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
 * The item sweep (items/item_tick.cpp, ItemTicker::sweep): items that
 * belong to nobody and to no place are removed, the rest are left alone, and
 * a Seyan'Du sword that lost its owner is voided, on a blank world.
 */
#include "testutil.h"

#include "core/server.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/item_ticker.h"

#include "fixture.h"

namespace {

void sweep_all()
{
    for (int n = 0; n < MAXITEM; n += 256) {
        game().item_ticker.tick(); /* each tick sweeps 256 item numbers, as well as ageing a few rows */
    }
}

} // namespace

TEST_CASE("the item sweep: an item a character claims but holds nowhere is thrown away, one held anywhere is kept")
{
    BlankWorld w;
    Character c = make_player({});
    Item lost = carry_item(c, Carried::pack, 0, {.name = "lost"});
    Item pack = carry_item(c, Carried::pack, 1, {.name = "pack"});
    Item worn = carry_item(c, Carried::worn, WN_HEAD, {.name = "worn"});
    Item spell = carry_item(c, Carried::pack, 2, {.name = "spell"});
    Item hand = carry_item(c, Carried::hand, 0, {.name = "hand"});
    Item depot = carry_item(c, Carried::pack, 3, {.name = "depot"});

    c->item[0] = 0;
    c->item[2] = 0;
    c->spell[0] = (unsigned)spell.nr();
    c->item[3] = 0;
    c->depot[0] = (unsigned)depot.nr();
    sweep_all();
    CHECK(lost->used == USE_EMPTY);
    CHECK(pack->used == USE_ACTIVE);
    CHECK(worn->used == USE_ACTIVE);
    CHECK(spell->used == USE_ACTIVE);
    CHECK(hand->used == USE_ACTIVE);
    CHECK(depot->used == USE_ACTIVE);
}

TEST_CASE("the item sweep: a depot item of a creature that is not a player is not a held item")
{
    BlankWorld w;
    Character npc = make_npc({.name = "Npc"});
    Item stored = carry_item(npc, Carried::pack, 0, {.name = "stored"});

    npc->item[0] = 0;
    npc->depot[0] = (unsigned)stored.nr();
    sweep_all();
    CHECK(stored->used == USE_EMPTY);
}

TEST_CASE("the item sweep: an item carried by a character who no longer exists is thrown away")
{
    BlankWorld w;
    Character c = make_player({});
    Item it = carry_item(c, Carried::pack, 0, {.name = "orphan"});

    c->used = USE_EMPTY;
    sweep_all();
    CHECK(it->used == USE_EMPTY);
}

TEST_CASE("the item sweep: an item on the ground is kept where its tile holds it and thrown away where it does not")
{
    BlankWorld w;
    Item stays = make_item({.name = "stays", .x = 30, .y = 30});
    Item strays = make_item({.name = "strays", .x = 31, .y = 30});

    Tile::at(31, 30)->it = 0;
    sweep_all();
    CHECK(stays->used == USE_ACTIVE);
    CHECK(strays->used == USE_EMPTY);
}

TEST_CASE("the item sweep: a Seyan'Du sword with no owner becomes the void sword where it lies, and its carrier is "
          "updated")
{
    BlankWorld w;
    Character c = make_player({});

    define_item_template(IT_SEYANSWORD_VOID, {.name = "void sword", .flags = IF_TAKE});
    Item sword = carry_item(c, Carried::worn, WN_RHAND, {.name = "sword", .driver = IDR_SEYANSWORD});
    Item owned = carry_item(c, Carried::pack, 4, {.name = "owned", .driver = IDR_SEYANSWORD});

    Item lying = make_item({.name = "sword", .driver = IDR_SEYANSWORD, .x = 30, .y = 31});

    SeyanSwordData(owned).set_owner(c.nr());
    sword->flags &= ~IF_UPDATE;
    c->flags &= ~CF_UPDATE;
    sweep_all();
    CHECK(c.has(CF_UPDATE)); /* he fights with another sword now, and sees it */
    CHECK(sword.has(IF_UPDATE));
    CHECK(lying->temp == IT_SEYANSWORD_VOID);
    CHECK(lying->x == 30);
    CHECK(lying->y == 31);
    CHECK(sword->temp == IT_SEYANSWORD_VOID);
    CHECK(sword->driver != IDR_SEYANSWORD);
    CHECK(sword->carried == (unsigned)c.nr());
    CHECK(owned->driver == IDR_SEYANSWORD);
}

/* every row of the map visited once, four a tick: things on the ground change with time then */
static void visit_all()
{
    for (int row = 0; row < MAPY; row += 4) {
        game().item_ticker.tick();
    }
}

TEST_CASE("things on the ground: a lamp goes off when its time is over, but not under somebody who stands there")
{
    BlankWorld w;
    const ItemSpec lamp = {.name = "lamp", .flags = IF_USE, .x = ARENA_X, .y = ARENA_Y};
    const Item free = make_item(lamp);
    const Item stood_on = make_item({.name = "lamp", .flags = IF_USE, .x = ARENA_X + 5, .y = ARENA_Y});
    const Item forever = make_item({.name = "lamp", .flags = IF_USE, .x = ARENA_X + 8, .y = ARENA_Y});

    free->active = stood_on->active = 1;
    forever->active = 0xffffffff;
    make_player({.name = "Ann", .x = ARENA_X + 5, .y = ARENA_Y});
    visit_all();
    CHECK(free->active == 0u);
    CHECK(stood_on->active == 1u);
    CHECK(forever->active == 0xffffffff);
}

TEST_CASE("things on the ground: an open door shuts when its time is over, and blood wiped off comes back")
{
    BlankWorld w;
    const Item door = make_item(
            {.name = "door", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_DOOR, .x = ARENA_X, .y = ARENA_Y});
    const Item blood = make_item({.name = "blood",
                                  .flags = IF_USE | IF_EXPIREPROC,
                                  .driver = IDR_BLOODPENTA,
                                  .x = ARENA_X + 5,
                                  .y = ARENA_Y});

    door->active = 1;
    for (int place = 1; place <= 3; place++) {
        game().sprites.add(5000 + place, "things/blood." + std::to_string(place));
    }
    blood->sprite[0] = 5002;
    BloodPentagramData(blood).set_state(1);
    visit_all();
    CHECK(door->active == 0u);
    CHECK(door.has(IF_MOVEBLOCK));
    CHECK(BloodPentagramData(blood).state() == 2u);
    CHECK(blood->sprite[0] == 5003);
}

TEST_CASE("things on the ground: what wears by the light lying there wears faster in the light")
{
    BlankWorld w;
    const auto thing = [](int x, int light) {
        const Item it = make_item({.name = "ice", .flags = IF_TAKE | IF_LIGHTAGE, .x = x, .y = ARENA_Y});

        it->max_age[0] = 1000000;
        Tile::at(x, ARENA_Y)->light = (unsigned char)light;
        return it;
    };
    const Item dark = thing(ARENA_X, 0), lit = thing(ARENA_X + 5, 100);

    globals()->dlight = 0;
    visit_all();
    CHECK(dark->current_age[0] > 0u);
    CHECK(lit->current_age[0] == dark->current_age[0] * (1 + 100 * 2));
}

TEST_CASE("things on the ground: what is taken away at the end of its age leaves its tile free")
{
    BlankWorld w;
    const Item old = make_item({.name = "bread", .x = ARENA_X, .y = ARENA_Y});

    old->max_age[0] = 1;
    old->damage_state = 4; /* the last state before it is gone */
    visit_all();
    CHECK(old->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X, ARENA_Y)->it == 0u);
}

TEST_CASE("things on the ground: a pentagram nobody has touched makes its guards by itself")
{
    BlankWorld w;
    const Item penta =
            make_item({.name = "pentagram", .flags = IF_USE, .driver = IDR_PENTAGRAM, .x = ARENA_X, .y = ARENA_Y});

    for (int n = 0; n < 23; n++) {
        define_char_template(CT_PENTA1ST + n, {.name = "Penta"});
    }
    PentagramData(penta).set_number(1);
    int guards = 0;

    for (int round = 0; round < 400 && !guards; round++) { /* one visit in 18 makes one */
        visit_all();
        for (Character c : Character::all()) {
            guards += (int)c->npc_state.spawned_by == penta.nr();
        }
    }
    CHECK(guards == 1);
}

TEST_CASE("the item sweep: a whole round counts the items in use")
{
    BlankWorld w;

    make_item({.name = "one", .x = 30, .y = 30});
    make_item({.name = "two", .x = 31, .y = 30});
    sweep_all();
    CHECK(globals()->item_cnt == 2);
}
