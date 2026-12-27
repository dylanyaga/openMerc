/**************************************************************************

This file is part of 'Mercenaries of Astonia v2'
Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
All rights reserved.

openMerc, the 2026 modernization: Dylan Yaga.
If you use this version, please credit both: "based on the Mercenaries
of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The test fixture (fixture.h): a blank world and what its builders make. */
#include "testutil.h"

#include "core/server.h"
#include "app/game.h"
#include "fixture.h"

TEST_CASE("fixture: a blank world has plain ground and nobody on it")
{
    BlankWorld w;
    int used = 0;

    for (int cn = 1; cn < MAXCHARS; cn++) {
        used += world.chars[cn].used != USE_EMPTY;
    }
    for (int in = 1; in < MAXITEM; in++) {
        used += world.items[in].used != USE_EMPTY;
    }
    CHECK(used == 0);
    CHECK(world.map[ARENA_X + ARENA_Y * MAPX].sprite == PLAIN_GROUND);
    CHECK(world.map[ARENA_X + ARENA_Y * MAPX].ch == 0);
}

TEST_CASE("fixture: a player stands where it was put, with the values it was given")
{
    BlankWorld w;
    Character a = make_player({.name = "Ann", .attrib = 30, .hp = 80, .x = ARENA_X + 3, .y = ARENA_Y + 4});

    REQUIRE(a);
    CHECK(std::string(a->name) == "Ann");
    CHECK(a.is_player());
    CHECK(a->x == ARENA_X + 3);
    CHECK(a->y == ARENA_Y + 4);
    CHECK(world.map[(ARENA_X + 3) + (ARENA_Y + 4) * MAPX].ch == (unsigned)a.nr());
    CHECK(a->attrib[AT_STREN][ST_BARE] == 30);
    CHECK(a->hp[ST_TOTAL] == 80);
    CHECK(a->a_hp == 80 * 1000);
}

TEST_CASE("fixture: an NPC is not a player and keeps its brain number")
{
    BlankWorld w;
    Character n = make_npc({.name = "Rat", .flags = CF_PLAYER | CF_RESPAWN, .special = NSP_NONE});

    REQUIRE(n);
    CHECK_FALSE(n.is_player());
    CHECK_FALSE(n.has(CF_RESPAWN));
    CHECK(std::string(n->name) == "Rat");
}

TEST_CASE("fixture: an item lies on the ground or is carried")
{
    BlankWorld w;
    Character a = make_player({});
    Item floor = make_item({.name = "stone", .x = ARENA_X + 5, .y = ARENA_Y});
    Item held = make_item({.name = "coin", .value = 7, .carrier = a});

    REQUIRE(floor);
    REQUIRE(held);
    CHECK(world.map[(ARENA_X + 5) + ARENA_Y * MAPX].it == (unsigned)floor.nr());
    CHECK(std::string(floor->name) == "stone");
    CHECK(held->value == 7);
    CHECK(held->carried == (unsigned)a.nr());
}

TEST_CASE("fixture: a template the test defines is what the game makes by its number")
{
    BlankWorld w;

    define_item_template(IT_REDFLOWER, {.name = "flower", .value = 3});
    Item it = Item::create(IT_REDFLOWER);

    REQUIRE(it);
    CHECK(std::string(it->name) == "flower");
    CHECK(it->value == 3);
}

TEST_CASE("fixture: ticks run and told() hands over what a player was told once")
{
    BlankWorld w;
    Character a = make_player({});
    Listener l(MAXPLAYER - 2);

    l.attach(a.nr());
    const int before = world.globals->ticker;

    tick(3);
    CHECK(world.globals->ticker == before + 3);
    a.log(1, "hello");
    std::vector<std::string> lines = told(l);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0] == "hello");
    CHECK(told(l).empty());
}
