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
 * The world jobs in populate.cpp: remove (everything but the players), then
 * populate (the NPCs come back).
 */
#include "testutil.h"

#include <set>

#include "core/server.h"
#include "Common/itemdrivers.h"
#include "core/effects.h"
#include "core/npc_special.h"
#include "app/game.h"

/* every item a character carries, wears, casts or keeps in a depot */
static std::set<int> items_of(int cn)
{
    std::set<int> out;
    struct character &c = world.chars[cn];

    for (int m = 0; m < 40; m++) {
        if (c.item[m]) {
            out.insert(c.item[m]);
        }
    }
    for (int m = 0; m < 20; m++) {
        if (c.worn[m]) {
            out.insert(c.worn[m]);
        }
    }
    for (int m = 0; m < 20; m++) {
        if (c.spell[m]) {
            out.insert(c.spell[m]);
        }
    }
    for (int m = 0; m < 62; m++) {
        if (c.depot[m]) {
            out.insert(c.depot[m]);
        }
    }
    if (c.citem) {
        out.insert(c.citem);
    }
    return out;
}

static int count_effects(int type)
{
    int n, cnt = 0;

    for (n = 1; n < MAXEFFECT; n++) {
        if (world.effects[n].used != USE_EMPTY && world.effects[n].type == type) {
            cnt++;
        }
    }
    return cnt;
}

TEST_CASE("remove: the players and their items stay, the NPCs and loose items go; populate brings the NPCs back")
{
    OpenWorld w;
    std::vector<int> players;
    std::set<int> player_items, built, npc_templates;
    int n, npc = first_npc();

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_EMPTY) {
            continue;
        }
        if (world.chars[n].flags & CF_PLAYER) {
            players.push_back(n);
        }
        if ((world.chars[n].flags & CF_PLAYER) || world.chars[n].corpse.was_player) // players and their corpses
        {
            for (int in : items_of(n)) {
                player_items.insert(in);
            }
        } else if (world.chars[n].used == USE_ACTIVE && !(world.chars[n].flags & CF_BODY) &&
                   (world.char_templates[world.chars[n].temp].flags & CF_RESPAWN)) {
            npc_templates.insert(world.chars[n].temp); // those that respawn by themselves
        }
    }
    for (n = 1; n < MAXITEM; n++) {
        if (world.items[n].used != USE_EMPTY && !(world.items[n].flags & IF_TAKE) && !world.items[n].carried &&
            world.items[n].driver != IDR_TOMB) {
            built.insert(n);
        }
    }
    REQUIRE(players.size() == 2);
    REQUIRE(!player_items.empty());
    REQUIRE(npc);
    REQUIRE(!built.empty());
    world.chars[players[0]].player.companion = npc; // a link that must not survive
    world.chars[players[0]].attack_cn = npc;

    game().populator.remove();

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_EMPTY) {
            continue;
        }
        INFO("character ", n);
        const bool player_or_corpse = (world.chars[n].flags & CF_PLAYER) || world.chars[n].corpse.was_player;
        CHECK(player_or_corpse);
    }
    for (int cn : players) {
        CHECK(v(world.chars[cn].used) != USE_EMPTY);
    }
    for (int in : player_items) {
        INFO("player item ", in);
        CHECK(v(world.items[in].used) != USE_EMPTY);
    }
    for (int in : built) {
        INFO("built item ", in);
        CHECK(v(world.items[in].used) != USE_EMPTY);
    }
    CHECK(v(world.chars[players[0]].player.companion) == 0);
    CHECK(v(world.chars[players[0]].attack_cn) == 0);
    CHECK(count_effects(FX_RESPAWNTIMER) == 0);
    CHECK(count_effects(FX_RESPAWNMIST) == 0);

    /* the map points only at what is left, and every item left belongs somewhere */
    for (int m = 0; m < MAPX * MAPY; m++) {
        if (world.map[m].ch) {
            INFO("tile ", m);
            CHECK(v(world.chars[world.map[m].ch].used) != USE_EMPTY);
        }
        if (world.map[m].it) {
            INFO("tile ", m);
            CHECK(v(world.items[world.map[m].it].used) != USE_EMPTY);
        }
    }
    for (n = 1; n < MAXITEM; n++) {
        if (world.items[n].used == USE_EMPTY) {
            continue;
        }
        INFO("item ", n);
        const bool belongs = player_items.count(n) || built.count(n) || world.items[n].driver == IDR_TOMB;
        CHECK(belongs);
    }

    /* populate: every kind of NPC that lived before and respawns by itself gets
	   its respawn timer again (the others, e.g. what spawner items make, come
	   back the way they came, as in a fresh world) */
    game().populator.populate();
    std::set<int> timers;
    for (n = 1; n < MAXEFFECT; n++) {
        if (world.effects[n].used != USE_EMPTY && world.effects[n].type == FX_RESPAWNTIMER) {
            timers.insert(world.effects[n].data[FXD_TEMPLATE]);
        }
    }
    REQUIRE(npc_templates.size() > 100);
    for (int t : npc_templates) {
        INFO("template ", t);
        CHECK(timers.count(t) == 1);
    }
}

TEST_CASE("init_lights: the light of who stands on the map is in it, as items' light is")
{
    OpenWorld w;
    const int cn = first_npc();

    REQUIRE(cn != 0);
    const int x = world.chars[cn].x, y = world.chars[cn].y, m = x + y * MAPX;

    world.map[m].ch = cn;
    world.chars[cn].light = 0;
    game().populator.init_lights();
    const int dark = world.map[m].light;

    world.chars[cn].light = 200;
    game().populator.init_lights();
    CHECK(world.map[m].light == dark + 200);
}
