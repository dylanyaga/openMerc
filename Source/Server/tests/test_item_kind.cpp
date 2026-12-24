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
#include "fixture.h"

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
    for (int nr :
         {IDR_NONE, IDR_HOLYWATER, IDR_SEYANSWORD, IDR_SPIDERWEB, IDR_PERSONAL, IDR_GREENBALL, IDR_QUESTITEM}) {
        INFO("driver ", nr);
        CHECK(&item_kind(nr) == &item_kind(IDR_HOLYWATER));
        CHECK(&item_kind(nr) == &inert_kind);
    }

    std::set<const ItemKind *> kinds;
    for (int nr = 0; nr < IDR_COUNT; nr++) {
        kinds.insert(&item_kind(nr));
    }
    /* 72 drivers: 60 kinds of their own, one for the 3 creating drivers,
       one for the 2 doors, one for the 7 inert ones (driver 0: decoration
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
    BlankWorld w;
    Item it = make_item({.name = "vase", .x = ARENA_X, .y = ARENA_Y});
    const int in = it.nr();
    Character none;
    const ItemKind &unknown = item_kind(-1);
    std::string id = " (" + std::to_string(in) + ")";
    std::string name = std::string(" for item ") + it->name + id;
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

TEST_CASE("item kind: a kind that needs a user, used by no one, does nothing to anyone")
{
    BlankWorld w;

    define_item_template(IT_BLANK, {.name = "blank"});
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
    CHECK(users > 0);
}
