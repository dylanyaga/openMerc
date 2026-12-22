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

    SeyanSwordData(owned).set_owner(c.nr());
    sweep_all();
    CHECK(sword->temp == IT_SEYANSWORD_VOID);
    CHECK(sword->driver != IDR_SEYANSWORD);
    CHECK(sword->carried == (unsigned)c.nr());
    CHECK(owned->driver == IDR_SEYANSWORD);
}

TEST_CASE("the item sweep: a whole round counts the items in use")
{
    BlankWorld w;

    make_item({.name = "one", .x = 30, .y = 30});
    make_item({.name = "two", .x = 31, .y = 30});
    sweep_all();
    CHECK(globals()->item_cnt == 2);
}
