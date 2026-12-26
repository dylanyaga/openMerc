/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The rules of world_rules.h can fail: each is broken by hand and says so, and says nothing of a world that is well. */
#include "testutil.h"

#include <string>
#include <vector>

#include "client_player.h"
#include "core/world.h"
#include "fixture.h"
#include "game/items/item_data.h"
#include "storage/db/record_fields.h"
#include "storage/record_toml.h"
#include "world_rules.h"

namespace {

/* the first thing that is wrong, "" for nothing */
std::string first(const std::vector<std::string> &broken)
{
    return broken.empty() ? "" : broken.front();
}

/* a little world with something of everything: a player at his client with a sword on, a lamp in the pack and a thing in
   the hand, a companion, an NPC, a lamp on the ground, a grave */
struct Village {
    BlankWorld w;
    ClientPlayer ann;
    Character bob, ghost;
    Item sword, thing, lamp;

    Village()
        : ann({.name = "Ann"}), bob(make_npc({.name = "Bob", .x = ARENA_X + 5})),
          ghost(make_npc({.name = "Ghost", .x = ARENA_X + 7})),
          sword(carry_item(ann.c, Carried::worn, WN_RHAND, {.name = "sword", .placement = PL_WEAPON})),
          thing(carry_item(ann.c, Carried::hand)), lamp(make_item({.name = "lamp", .x = ARENA_X, .y = ARENA_Y + 3}))
    {
        define_item_template(IT_TOMBSTONE, {.name = "grave", .flags = 0, .driver = IDR_TOMB});
        ann.c->player.companion = ghost.nr();
        ghost->npc_state.master = ann.c.nr();
        carry_item(ann.c, Carried::pack, 2);
        lamp->light[0] = 40;
        lamp.shine(1);
        const Character victim = make_npc({.name = "Victim", .x = ARENA_X + 9});
        carry_item(victim, Carried::pack, 0);
        victim.die(Character());
        ann.c.recompute();
        tick(60);
    }
    /* Victim's body */
    int body() const
    {
        for (int cn = 1; cn < MAXCHARS; cn++) {
            if (world.chars[cn].used && (world.chars[cn].flags & CF_BODY)) {
                return cn;
            }
        }
        return 0;
    }
};

} // namespace

TEST_CASE("the world's rules: a world that is well breaks none, also the tick after")
{
    Village v;

    CHECK(v.body() != 0);
    CHECK(first(broken_rules()) == "");
    CHECK(first(broken_light()) == "");
    tick();
    CHECK(first(broken_rules()) == "");
}

TEST_CASE("the world's rules: each thing is in one place and says so")
{
    Village v;
    const int ann = v.ann.c.nr();
    const std::string sword = "sword (" + std::to_string(v.sword.nr()) + ")", me = "Ann (" + std::to_string(ann) + ")";

    CHECK(first(broken_places()) == "");
    SUBCASE("in two slots")
    {
        v.bob->item[4] = (unsigned)v.sword.nr();
        const auto broken = broken_places();
        REQUIRE(broken.size() == 1);
        CHECK(has(broken[0], sword + " is also with "));
    }
    SUBCASE("on the ground and in a slot")
    {
        world.map[XY2M(ARENA_X + 2, ARENA_Y)].it = (unsigned)v.sword.nr();
        CHECK(first(broken_places()) == "tile 502,500: " + sword + " is also with " + me);
    }
    SUBCASE("in a slot, but not in use")
    {
        v.sword->used = USE_EMPTY;
        CHECK(first(broken_places()) == me + "'s body 8: " + sword + " is not in use");
    }
    SUBCASE("it says that somebody else has it")
    {
        v.sword->carried = (unsigned short)v.bob.nr();
        CHECK(first(broken_places()) ==
              me + "'s body 8: " + sword + " says that " + std::to_string(v.bob.nr()) + " has it");
    }
    SUBCASE("it says that it lies somewhere")
    {
        v.sword->x = 7;
        CHECK(first(broken_places()) == me + "'s body 8: " + sword + " says that it lies at 7,0");
    }
    SUBCASE("nobody has it")
    {
        v.ann.c->worn[WN_RHAND] = 0;
        CHECK(first(broken_places()) == sword + " is nowhere: it says that " + std::to_string(ann) + " has it, at 0,0");
    }
    SUBCASE("what is in the hand counts")
    {
        v.ann.c.hand().clear();
        CHECK(has(first(broken_places()), " is nowhere"));
    }
    SUBCASE("a lamp lies one tile beside where it says")
    {
        v.lamp->x++;
        CHECK(has(first(broken_places()), "tile 500,503: lamp"));
    }
    SUBCASE("a number that is no item's")
    {
        v.bob->depot[1] = MAXITEM;
        CHECK(has(first(broken_places()), " is no item's number"));
    }
}

TEST_CASE("the world's rules: tiles and characters name each other")
{
    Village v;

    CHECK(first(broken_tiles()) == "");
    SUBCASE("the tile forgot him")
    {
        world.map[v.bob.pos()].ch = 0;
        CHECK(has(first(broken_tiles()), "Bob"));
        CHECK(has(first(broken_tiles()), "the tile does not"));
    }
    SUBCASE("he is gone and the tile does not know")
    {
        v.bob->used = USE_EMPTY;
        CHECK(has(first(broken_tiles()), "tile 505,500 names Bob"));
        CHECK(has(first(broken_tiles()), "not in the game"));
    }
    SUBCASE("a second tile names him")
    {
        world.map[XY2M(ARENA_X + 6, ARENA_Y)].ch = (unsigned)v.bob.nr();
        CHECK(has(first(broken_tiles()), "tile 506,500 names Bob"));
    }
    SUBCASE("a tile waits for somebody who does not come")
    {
        world.map[XY2M(ARENA_X + 6, ARENA_Y)].to_ch = (unsigned)v.bob.nr();
        CHECK(has(first(broken_tiles()), "tile 506,500 waits for Bob"));
    }
    SUBCASE("a body without its grave")
    {
        for (Item it : Item::all()) {
            if (it->driver == IDR_TOMB) {
                TombData(it).set_body(0);
            }
        }
        CHECK(has(first(broken_tiles()), "the body of Victim"));
    }
}

TEST_CASE("the world's rules: values are what they are worked out to be, and looking changes nothing")
{
    Village v;

    CHECK(first(broken_values()) == "");
    v.sword->weapon[0] = 30;
    const struct character before = v.ann.c.rec();
    CHECK(first(broken_values()) ==
          "Ann (" + std::to_string(v.ann.c.nr()) + "): worked out again, these differ: weapon");
    CHECK(same_record(&before, &v.ann.c.rec(), character_fields, character_field_count));
    v.ann.c.update();
    CHECK(first(broken_values()) == ""); /* it is about to happen */
    tick();
    CHECK(first(broken_values()) == "");
    CHECK(v.ann.c->weapon == before.weapon + 30);

    v.sword->light[0] = 25;
    CHECK(has(first(broken_values()), "light"));
    CHECK(first(broken_light()) == ""); /* the map's light is as before */
}

TEST_CASE("the world's rules: nothing is above its most or below nothing, and worn things fit")
{
    Village v;
    const Character ann = v.ann.c;

    CHECK(first(broken_bounds()) == "");
    SUBCASE("gold")
    {
        ann->gold = -1;
        CHECK(has(first(broken_bounds()), "-1 gold"));
    }
    SUBCASE("the bank")
    {
        ann->player.bank = -5;
        CHECK(has(first(broken_bounds()), "-5 in the bank"));
    }
    SUBCASE("hitpoints")
    {
        v.bob->a_hp = v.bob->hp[ST_TOTAL] * 1000 + 1;
        CHECK(has(first(broken_bounds()), "hitpoints, of at most"));
    }
    SUBCASE("points")
    {
        ann->points = -1;
        CHECK(has(first(broken_bounds()), "-1 points"));
    }
    SUBCASE("an attribute")
    {
        ann->attrib[AT_WILL][ST_MAX] = 5;
        CHECK(has(first(broken_bounds()), "attribute 1 above"));
    }
    SUBCASE("a skill")
    {
        ann->skill[SK_LOCK][ST_MAX] = 5;
        ann->skill[SK_LOCK][ST_BARE] = 6;
        CHECK(has(first(broken_bounds()), "skill 7 above"));
    }
    SUBCASE("a sword on the head")
    {
        std::swap(ann->worn[WN_HEAD], ann->worn[WN_RHAND]);
        CHECK(has(first(broken_bounds()), "worn in slot 0"));
    }
    SUBCASE("two hands for one weapon, and a shield")
    {
        v.sword->placement |= PL_TWOHAND;
        carry_item(ann, Carried::worn, WN_LHAND, {.name = "shield", .placement = PL_SHIELD});
        CHECK(has(first(broken_bounds()), "a two-handed weapon"));
    }
}

TEST_CASE("the world's rules: links lead both ways")
{
    Village v;

    CHECK(first(broken_links()) == "");
    SUBCASE("a companion of nobody")
    {
        v.ghost->npc_state.master = 0;
        CHECK(has(first(broken_links()), "'s companion is Ghost"));
    }
    SUBCASE("a player whose client plays somebody else")
    {
        v.ann.c->connection = 0;
        CHECK(has(first(broken_links()), "plays Ann"));
    }
    SUBCASE("a fight with nobody")
    {
        v.bob->attack_cn = MAXCHARS - 1;
        CHECK(has(first(broken_links()), "who is not there"));
    }
    SUBCASE("a grave without its body")
    {
        world.chars[v.body()].used = USE_EMPTY;
        CHECK(has(first(broken_links()), "who is no body"));
    }
    SUBCASE("two graves for one body")
    {
        const Item second =
                make_item({.name = "grave", .flags = 0, .driver = IDR_TOMB, .x = ARENA_X, .y = ARENA_Y + 8});
        TombData(second).set_body(v.body());
        CHECK(has(first(broken_links()), "two graves hold Victim"));
    }
}

TEST_CASE("the world's rules: the map's light is what its lamps give")
{
    Village v;

    CHECK(first(broken_light()) == "");
    world.map[v.lamp->x + v.lamp->y * MAPX].it = 0; /* taken away, and its light forgotten */
    v.lamp->used = USE_EMPTY;
    CHECK(has(first(broken_light()), "its lamps give 0"));
}

TEST_CASE("the world's rules: the server says when it repairs its world")
{
    Village v;
    LogWatch watch;

    tick(300); /* longer than a round over the map */
    CHECK(first(repairs(watch.lines())) == "");
    world.map[v.bob.pos() + 1].it = (unsigned)v.lamp.nr();
    tick(300);
    CHECK(has(first(repairs(watch.lines())), "it reset from"));
    CHECK(first(repairs(watch.lines())) == ""); /* each is told once */
}
