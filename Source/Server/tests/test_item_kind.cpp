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
 * The item kinds (item_kind.h, items.h) and the table mapping the drivers
 * to them (item_kind.cpp).
 */
#include "testutil.h"

#include <string.h>

#include <set>

#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"
#include "game/items/kinds/kinds.h"
#include "app/game.h"

static bool is(const ItemKind &kind, int driver)
{
    return &item_kind(driver) == &kind;
}

TEST_CASE("item kind: the kind of each driver")
{
    CHECK(is(door_kind, IDR_DOOR));
    CHECK(is(lockpick_kind, IDR_LOCKPICK));
    CHECK(is(trap_kind, IDR_TRAP));
    CHECK(dynamic_cast<const FloorKind *>(&item_kind(IDR_TRAP)) != nullptr);
    CHECK(is(arena_gate_kind, IDR_ARENAGATE));
    CHECK(is(floor_portal_kind, IDR_FLOORPORTAL));
    CHECK(is(blood_penta_kind, IDR_BLOODPENTA));
    CHECK(is(spell_scroll_kind, IDR_SPELLSCROLL));
    CHECK(is(eye_collector_kind, IDR_EYECOLLECTOR));
    CHECK(is(lab9_door_kind, IDR_LAB9DOOR));
    CHECK(is(soulstone_kind, IDR_SOULSTONE));
    CHECK(is(campfire_kind, IDR_CAMPFIRE));
    /* the Seyan'du door is a door that only the Seyan'du open */
    CHECK(is(seyan_door_kind, IDR_SEYANDOOR));
    CHECK(!is(seyan_door_kind, IDR_DOOR));
}

TEST_CASE("item kind: drivers that behave the same share one kind")
{
    CHECK(&item_kind(IDR_INVISDOOR) == &item_kind(IDR_DOOR));
    CHECK(&item_kind(IDR_PERSONALCHEST) == &item_kind(IDR_CREATEITEM));
    CHECK(&item_kind(IDR_ATTACKTRIGGER) == &item_kind(IDR_CREATEITEM));
    for (int nr : {IDR_NONE, IDR_HOLYWATER, IDR_SEYANSWORD, IDR_SPIDERWEB, IDR_PERSONAL, IDR_GREENBALL}) {
        INFO("driver ", nr);
        CHECK(&item_kind(nr) == &item_kind(IDR_HOLYWATER));
        CHECK(&item_kind(nr) == &inert_kind);
    }

    std::set<const ItemKind *> kinds;
    for (int nr = 0; nr < IDR_COUNT; nr++) {
        kinds.insert(&item_kind(nr));
    }
    /* 71 drivers: 60 kinds of their own, one for the 3 creating drivers,
       one for the 2 doors, one for the 6 inert ones (driver 0: decoration
       such as the table with vase); every driver has a kind */
    CHECK(kinds.size() == 63);
    CHECK(kinds.count(&item_kind(-1)) == 0);
}

TEST_CASE("item kind: unknown drivers have the kind that knows nothing")
{
    const ItemKind &unknown = item_kind(-1);

    for (int nr : {(int)IDR_COUNT, 1000}) {
        INFO("driver ", nr);
        CHECK(&item_kind(nr) == &unknown);
    }
    CHECK(!is(inert_kind, -1));
}

TEST_CASE("item kind: what a kind doesn't override logs the unknown driver")
{
    OpenWorld w;
    int in = 0;

    for (int n = 1; n < MAXITEM && !in; n++) {
        if (world.items[n].used != USE_EMPTY && world.items[n].driver == IDR_NONE) {
            in = n;
        }
    }
    REQUIRE(in);
    Item it(in);
    Character none;
    const ItemKind &unknown = item_kind(-1);
    std::string id = " (" + std::to_string(in) + ")";
    std::string name = std::string(" for item ") + world.items[in].name + id;
    {
        LogTo log("kind.log");

        CHECK(unknown.use(none, it) == 0);
        CHECK(unknown.step(none, it) == 0);
        unknown.step_off(none, it);
        unknown.expire(it);
        unknown.look(none, it);
        /* known kinds: only what they lack */
        CHECK(item_kind(IDR_FLOORPORTAL).use(none, it) == 0); /* only stepped on: silent */
        item_kind(IDR_FLOORPORTAL).step_off(none, it);        /* silent */
        CHECK(item_kind(IDR_TRAP).use(none, it) == 0);        /* silent */
        item_kind(IDR_DOOR).step_off(none, it);               /* never stepped on */
        item_kind(IDR_DOOR).look(none, it);
    }
    std::string text = read_file("kind.log");
    auto count = [&](const std::string &s) {
        size_t n = 0;
        for (size_t p = text.find(s); p != std::string::npos; p = text.find(s, p + 1)) {
            n++;
        }
        return n;
    };
    CHECK(count("use_driver (use_driver.c): Unknown use_driver 0 for item " + std::to_string(in)) == 1);
    CHECK(count("unknown step driver 0" + name) == 3);
    CHECK(count("unknown expire driver 0" + name) == 1);
    CHECK(count("Unknown look_driver 0") == 2);
}

TEST_CASE("item kind: every item template that is used through its driver has one")
{
    OpenWorld w;
    std::set<int> missing;

    for (int n = 1; n < MAXTITEM; n++) {
        if (world.item_templates[n].used == USE_EMPTY || !(world.item_templates[n].flags & IF_USESPECIAL)) {
            continue;
        }
        int d = world.item_templates[n].driver;
        if (&item_kind(d) == &item_kind(-1)) {
            missing.insert(d);
        }
    }
    /* every one has a use: driver 0 items (the table with vase) are
	   decoration and the floor trap portal is only stepped on (both inert),
	   candles light. A template with a driver that knows nothing fails here. */
    CHECK(missing.empty());
}

TEST_CASE("item kind: a ring part with money in the hand works as with an empty hand")
{
    OpenWorld w;
    game().item_pool.init();
    const int pl = 1352; /* Tomtane */
    Character c(pl);
    const unsigned int money = 0x80000000u | 1234;

    /* a golden ring wants a gem: money is none, so nothing happens and the money stays */
    Item ring = Item::create(337);
    REQUIRE(ring);
    ring->carried = pl;
    c->citem = money;
    CHECK(item_kind(IDR_RINGPART).use(c, ring) == 0);
    CHECK(v(c->citem) == money);
    CHECK(ring.used());

    /* a piece of gold becomes a golden ring with nothing in the hand: the money stays in it */
    Item piece = Item::create(360);
    REQUIRE(piece);
    piece->carried = pl;
    c->item[0] = piece.nr();
    CHECK(item_kind(IDR_RINGPART).use(c, piece) == 1);
    CHECK(v(c->citem) == money);
    CHECK_FALSE(piece.used());
    bool got_ring = false;
    for (int n = 0; n < 40; n++) {
        if (c->item[n] && Item((int)c->item[n])->temp == 337) {
            got_ring = true;
        }
    }
    CHECK(got_ring);
}

TEST_CASE("item kind: a kind that needs a user, used by no one, does nothing to anyone")
{
    OpenWorld w;
    game().item_pool.init();

    int users = 0;
    for (int driver = 0; driver < 256; driver++) {
        if (!item_kind(driver).needs_user()) {
            continue;
        }
        users++;
        Item it = Item::create(IT_BLANK);
        REQUIRE(it);
        it->driver = driver;
        struct character before = world.chars[0];

        int ret = item_kind(driver).use(Character(), it);

        bool answers_one = driver == IDR_TELEPORT || driver == IDR_TELEPORTSCROLL || driver == IDR_TELEPORT3;
        INFO("driver ", driver);
        CHECK(ret == (answers_one ? 1 : 0));
        CHECK(memcmp(&before, &world.chars[0], sizeof(before)) == 0); /* record 0 untouched */
        it->used = USE_EMPTY;
    }
    CHECK(users >= 36);
}

TEST_CASE("item kind: a candle lights when used and goes out on its timer")
{
    OpenWorld w;
    game().item_pool.init();

    const int dorun = 1;
    for (int temp : {1130, 1149}) { /* Candle, Candle Group 2 */
        INFO("template ", temp);
        REQUIRE(world.item_templates[temp].driver == IDR_CANDLE);
        Item candle = Item::create(temp);
        REQUIRE(candle);
        candle->carried = dorun;
        REQUIRE(!candle->active);
        {
            LogTo log("candle.log");
            candle.use(Character(dorun), true);
        }
        CHECK(v(candle->active) == v(candle->duration)); /* lit: the template's light and lit sprite count */
        CHECK(v(candle->duration) > 0);
        CHECK(read_file("candle.log").find("Unknown use_driver") == std::string::npos);
        candle->used = USE_EMPTY;
    }
}

TEST_CASE("item kind: the table with vase is decoration: using it does nothing, silently")
{
    OpenWorld w;
    game().item_pool.init();

    REQUIRE(world.item_templates[1057].driver == IDR_NONE);
    bool highlighted = world.item_templates[1057].flags & IF_USESPECIAL; /* under the mouse */
    REQUIRE(highlighted);
    Item table = Item::create(1057);
    REQUIRE(table);
    std::string text;
    {
        LogTo log("table.log");
        CHECK(item_kind(table->driver).use(Character(1), table) == 0);
        text = read_file(log.file);
    }
    CHECK(text.find("Unknown use_driver") == std::string::npos);
    CHECK(!table->active);
    table->used = USE_EMPTY;
}

TEST_CASE("item kind: a growing mushroom gives its one mushroom, like a flower gives its flower")
{
    OpenWorld w;
    game().item_pool.init();

    /* a list of one template needs no chance: the flower driver does what the chest driver would */
    REQUIRE(world.item_templates[1133].driver == IDR_CREATEITEM);
    REQUIRE(world.item_templates[1133].data[0] == 1113);
    Item mushroom = Item::create(1133);
    REQUIRE(mushroom);
    Character dorun(1);
    int before = 0;
    for (auto [slot, it] : dorun.inventory()) {
        before += it->temp == 1113;
    }
    CHECK(item_kind(mushroom->driver).use(dorun, mushroom) == 1);
    int after = 0;
    for (auto [slot, it] : dorun.inventory()) {
        after += it->temp == 1113;
    }
    CHECK(after == before + 1);
    mushroom->used = USE_EMPTY;
}
