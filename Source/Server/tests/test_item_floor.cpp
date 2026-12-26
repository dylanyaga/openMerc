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
 * What is stepped on (items/kinds/floor.cpp): the arena gate, the campfire,
 * the floor portals, the gates of lab 13 and the traps, each by what it does
 * to the one who steps on it, on a blank world.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "game/items/kinds/kinds.h"

#include "fixture.h"

namespace {

const int FAR_X_PLACE = 650, FAR_Y_PLACE = 650;

struct Walker {
    Listener ear{MAXPLAYER - 1};
    Character c;

    explicit Walker(const CharSpec &spec = {}) : c(make_player(spec))
    {
        ear.attach(c.nr());
        told(ear);
    }
    std::string heard()
    {
        return all_told(ear);
    }
};

int step(Character c, Item it)
{
    return item_kind(it->driver).step(c, it);
}

Item floor_item(int driver, int x = 10, int y = 10)
{
    while (Tile::at(x, y)->it) {
        x++;
    }
    return make_item({.name = "floor", .flags = IF_STEPACTION, .driver = driver, .x = x, .y = y});
}

} // namespace

/* ---- the arena gate ---- */

namespace {

const int ARENA_FROM_X = 600, ARENA_FROM_Y = 600, ARENA_TO_X = 604, ARENA_TO_Y = 604;

Item arena_gate()
{
    Item it = floor_item(IDR_ARENAGATE);

    ArenaData(it).set_from(ARENA_FROM_X + ARENA_FROM_Y * MAPX);
    ArenaData(it).set_to(ARENA_TO_X + ARENA_TO_Y * MAPX);
    ArenaData(it).set_spawn(602 + 602 * MAPX);
    return it;
}

void define_arena_monsters()
{
    for (int n = CT_PENTA1ST; n <= CT_ARENALAST; n++) {
        define_char_template(n, {.name = "Arena monster"});
    }
    define_item_template(IT_ARENANOTE, {.name = "note", .flags = IF_TAKE});
}

} // namespace

TEST_CASE("the arena gate: the next monster of the arena is called up to fight, carrying the note that proves the win")
{
    BlankWorld w;
    define_arena_monsters();
    Walker v;
    Item gate = arena_gate();

    v.c->player.arena_monster = 3;
    CHECK(step(v.c, gate) == 1);
    int found = 0;

    for (Character m : Character::all()) {
        if (m->used == USE_ACTIVE && m->temp == CT_PENTA1ST + 3) {
            found++;
            CHECK(m->npc.die_at == globals()->ticker + minutes(5));
            CHECK(m->x >= ARENA_FROM_X);
            CHECK(m->x <= ARENA_TO_X);
            bool has_note = false;

            for (auto [slot, it] : m.inventory()) {
                has_note = has_note || it->temp == IT_ARENANOTE;
            }
            CHECK(has_note);
        }
    }
    CHECK(found == 1);
}

TEST_CASE("the arena gate: a winner with the note in hand or pack gains a rank, the note is taken, and no new fight "
          "starts")
{
    for (int in_hand = 0; in_hand < 2; in_hand++) {
        BlankWorld w;
        define_arena_monsters();
        Walker v;
        Item gate = arena_gate();
        Item note = in_hand ? carry_item(v.c, Carried::hand, 0, {.name = "note"})
                            : carry_item(v.c, Carried::pack, 5, {.name = "note"});

        INFO(in_hand);
        note->temp = IT_ARENANOTE;
        v.c->player.arena_monster = 3;
        CHECK(step(v.c, gate) == 1);
        CHECK(note->used == USE_EMPTY);
        CHECK(v.c->player.arena_monster == 4);
        CHECK(has(v.heard(), "A winner! You gain one arena-rank!"));
        for (Character m : Character::all()) {
            CHECK(m->temp != CT_PENTA1ST + 3);
        }
    }
}

TEST_CASE("the arena gate: past the last monster, a busy arena, a forfeit and a blocked spawn each stop the fight")
{
    BlankWorld w;
    define_arena_monsters();
    Walker v;
    Item gate = arena_gate();

    v.c->player.arena_monster = CT_ARENALAST - CT_PENTA1ST + 1;
    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "Please tell the gods to add more potent monsters to the arena."));

    v.c->player.arena_monster = 0;
    v.c->frx = ARENA_FROM_X + 1;
    v.c->fry = ARENA_FROM_Y + 1;
    CHECK(step(v.c, gate) == 1);
    CHECK(has(v.heard(), "You forfeit this fight."));

    v.c->frx = 0;
    v.c->fry = 0;
    Character squatter = make_npc({.name = "Squatter", .x = ARENA_TO_X, .y = ARENA_TO_Y});

    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "The arena is busy. Please come back later."));
    game().map.remove(squatter);

    for (int y = ARENA_FROM_Y - 10; y < ARENA_TO_Y + 10; y++) {
        for (int x = ARENA_FROM_X - 10; x < ARENA_TO_X + 10; x++) {
            Tile::at(x, y)->flags |= MF_MOVEBLOCK;
        }
    }
    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "Please tell the gods that the arena isn't working."));
}

/* ---- the campfire ---- */

TEST_CASE("campfires: stepping on one burns the walker with a fire spell, and stepping off ends it")
{
    BlankWorld w;
    define_item_template(IT_BLANK, {.name = "blank", .flags = IF_TAKE});
    Walker v;
    Item fire = floor_item(IDR_CAMPFIRE);

    fire->temp = 777;
    fire->sprite[1] = 4321;
    CHECK(step(v.c, fire) == 0);
    CHECK(has(v.heard(), "Outch!"));
    Item burning;

    for (auto [slot, it] : v.c.spells()) {
        burning = it;
    }
    REQUIRE(burning);
    CHECK(std::string(burning->name) == "Fire");
    CHECK(burning->hp[IB_WORN] == -5000);
    CHECK(burning->temp == 777);
    CHECK(burning->sprite[1] == 4321);
    CHECK(burning->flags == (IF_SPELL | IF_PERMSPELL));

    item_kind(IDR_CAMPFIRE).step_off(v.c, fire);
    CHECK(burning->used == USE_EMPTY);
    int left = 0;

    for (auto [slot, it] : v.c.spells()) {
        (void)slot;
        left += it ? 1 : 0;
    }
    CHECK(left == 0);
    item_kind(IDR_CAMPFIRE).step_off(v.c, fire); /* nothing burns: nothing happens */
}

TEST_CASE("campfires: nobody heals in the fire, and whoever has left it does again")
{
    BlankWorld w;
    define_item_template(IT_BLANK, {.name = "blank", .flags = IF_TAKE});
    Walker v;
    Item fire = floor_item(IDR_CAMPFIRE);

    fire->temp = 777;
    step(v.c, fire);
    tick(1);
    CHECK(v.c.has(CF_NOHPREG));

    item_kind(IDR_CAMPFIRE).step_off(v.c, fire);
    tick(1);
    CHECK_FALSE(v.c.has(CF_NOHPREG));
}

/* ---- floor portals ---- */

TEST_CASE("floor portals: stepping on one puts the walker on its target tile, or beside it when that is taken")
{
    BlankWorld w;
    Walker v;
    Item portal = floor_item(IDR_FLOORPORTAL);

    TeleportData(portal).set_x(FAR_X_PLACE);
    TeleportData(portal).set_y(FAR_Y_PLACE);
    CHECK(step(v.c, portal) == 2);
    CHECK(v.c->x == FAR_X_PLACE);
    CHECK(v.c->y == FAR_Y_PLACE);
    CHECK(Tile::at(ARENA_X, ARENA_Y)->ch == 0u);
    CHECK(Tile::at(FAR_X_PLACE, FAR_Y_PLACE)->ch == (unsigned)v.c.nr());

    /* the target taken: the next of the five tiles (up, down, right, left) */
    Character other = make_player({.name = "Other", .x = ARENA_X + 10, .y = ARENA_Y + 10});

    TeleportData(portal).set_x(FAR_X_PLACE);
    TeleportData(portal).set_y(FAR_Y_PLACE);
    CHECK(step(other, portal) == 2);
    CHECK(other->x == FAR_X_PLACE);
    CHECK(other->y == FAR_Y_PLACE - 1);
}

TEST_CASE("floor portals: a bad target, no walker or no free landing tile fails silently")
{
    BlankWorld w;
    Walker v;
    Item portal = floor_item(IDR_FLOORPORTAL);

    TeleportData(portal).set_x(0);
    TeleportData(portal).set_y(0);
    CHECK(step(v.c, portal) == -1);
    CHECK(v.c->x == ARENA_X);

    TeleportData(portal).set_x(FAR_X_PLACE);
    TeleportData(portal).set_y(FAR_Y_PLACE);
    CHECK(step(Character(), portal) == -1);

    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            Tile::at(FAR_X_PLACE + dx, FAR_Y_PLACE + dy)->flags |= MF_MOVEBLOCK;
        }
    }
    CHECK(step(v.c, portal) == -1);
    CHECK(v.c->x == ARENA_X);
}

/* ---- lab 13 ---- */

TEST_CASE("lab 13 gate one: only the classes it names may enter, and only with nothing on them, and their spells are "
          "stripped")
{
    BlankWorld w;
    Walker bare({.name = "Bare", .kindred = KIN_MERCENARY | KIN_MALE});
    Item gate = floor_item(IDR_LAB13GATE1);

    Item spell = carry_item(bare.c, Carried::pack, 0, {.name = "spell"});

    bare.c->item[0] = 0;
    bare.c->spell[0] = (unsigned)spell.nr();
    CHECK(step(bare.c, gate) == 1);
    CHECK(spell->used == USE_EMPTY);
    CHECK(bare.c->spell[0] == 0u);

    Character seyan = make_player({.name = "Seyan", .kindred = KIN_SEYAN_DU | KIN_MALE, .x = ARENA_X + 5});
    Listener seyan_ear(MAXPLAYER - 2);

    seyan_ear.attach(seyan.nr());
    told(seyan_ear);
    CHECK(step(seyan, gate) == -1);
    CHECK(has(all_told(seyan_ear),
              "This portal opens only for Harakim, Templars, Mercenaries, Warrior and Sorcerers."));
}

TEST_CASE("lab 13 gate one: anything in the hand, the pack or worn keeps the walker out")
{
    for (int where = 0; where < 3; where++) {
        BlankWorld w;
        Walker v;
        Item gate = floor_item(IDR_LAB13GATE1);

        INFO(where);
        if (where == 0) {
            carry_item(v.c, Carried::hand, 0, {.name = "thing"});
        } else if (where == 1) {
            carry_item(v.c, Carried::pack, 9, {.name = "thing"});
        } else {
            carry_item(v.c, Carried::worn, WN_HEAD, {.name = "thing"});
        }
        CHECK(step(v.c, gate) == -1);
        CHECK(has(v.heard(), "You may not pass unless you leave all your items behind."));
    }
}

namespace {

/* the room of the lab 13 test: a gatekeeper at rest, the door shut, nobody and nothing in the way */
struct Lab13 {
    Character keeper;

    Lab13()
    {
        keeper = make_npc({.name = "Gatekeeper", .x = ARENA_X + 30});
        keeper->temp = CT_GATEKEEPER;
        keeper->a_hp = keeper->hp[ST_TOTAL] * 1000;
        keeper->a_mana = keeper->mana[ST_TOTAL] * 1000;
        Item door(IN_LAB13DOOR);

        door->used = USE_ACTIVE;
        DoorData(door).set_locked(1);
    }
};

} // namespace

TEST_CASE("lab 13 gate two: a lone player with a rested gatekeeper and a shut door goes in, losing his spells and the "
          "key")
{
    BlankWorld w;
    Lab13 room;
    Walker v;
    Item gate = floor_item(IDR_LAB13GATE2);
    Item key = carry_item(v.c, Carried::pack, 3, {.name = "key"});
    Item spell = carry_item(v.c, Carried::pack, 4, {.name = "spell"});
    Item held = carry_item(v.c, Carried::hand, 0, {.name = "held key"});

    key->temp = IT_GORGE13KEY;
    held->temp = IT_GORGE13KEY;
    v.c->item[4] = 0;
    v.c->spell[0] = (unsigned)spell.nr();
    CHECK(step(v.c, gate) == 1);
    CHECK(key->used == USE_EMPTY);
    CHECK(held->used == USE_EMPTY);
    CHECK(v.c.hand().empty());
    CHECK(spell->used == USE_EMPTY);
}

TEST_CASE("lab 13 gate two: another player inside, or a key or tombstone lying there, keeps him out")
{
    BlankWorld w;
    Lab13 room;
    Walker v;
    Item gate = floor_item(IDR_LAB13GATE2);

    Character inside = make_player({.name = "Inside", .x = 60, .y = 600});

    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "You may not pass while another player is inside."));
    game().map.remove(inside);

    Character inside2 = make_player({.name = "Inside2", .x = 40, .y = 596});

    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "another player is inside"));
    game().map.remove(inside2);

    Item key = make_item({.name = "key", .x = 70, .y = 600});

    key->temp = IT_GORGE13KEY;
    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "The Final Test is waiting for a certain item to expire, please try again later."));
    key->temp = IT_TOMBSTONE;
    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "The Final Test is waiting"));
    key->used = USE_EMPTY;
    Tile::at(70, 600)->it = 0;

    Item key2 = make_item({.name = "key", .x = 42, .y = 598});

    key2->temp = IT_GORGE13KEY;
    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "The Final Test is waiting"));
}

TEST_CASE(
        "lab 13 gate two: a tired gatekeeper, or doors that are not shut yet, keep him out; so does not being a player")
{
    BlankWorld w;
    Lab13 room;
    Walker v;
    Item gate = floor_item(IDR_LAB13GATE2);

    room.keeper->a_hp = room.keeper->hp[ST_TOTAL] * 800;
    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "The Gatekeeper is currently busy. Please try again in a few minutes."));
    room.keeper->a_hp = room.keeper->hp[ST_TOTAL] * 1000;
    room.keeper->a_mana = room.keeper->mana[ST_TOTAL] * 800;
    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "The Gatekeeper is currently busy."));
    room.keeper->a_mana = room.keeper->mana[ST_TOTAL] * 1000;

    DoorData(Item(IN_LAB13DOOR)).set_locked(0);
    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "The doors aren't closed again yet. Please try again in a few minutes."));
    DoorData(Item(IN_LAB13DOOR)).set_locked(1);

    Character monster = make_npc({.name = "Monster", .x = ARENA_X + 5});

    CHECK(step(monster, gate) == -1);
    game().map.remove(room.keeper);
    room.keeper->used = USE_EMPTY; /* no gatekeeper at all */
    CHECK(step(v.c, gate) == -1);
    CHECK(has(v.heard(), "The Gatekeeper is currently busy."));
}

/* ---- traps ---- */

namespace {

Item trap(int type, int link = 0)
{
    Item it = floor_item(IDR_TRAP);

    TrapData(it).set_type(type);
    TrapData(it).set_link(link);
    return it;
}

} // namespace

TEST_CASE("traps: a creature that is not a player is only told it was lucky")
{
    BlankWorld w;
    Character monster = make_npc({.name = "Monster"});
    Item t = trap(0);
    const int hp = monster->a_hp;

    CHECK(step(monster, t) == 0);
    CHECK(monster->a_hp == hp);
}

TEST_CASE("traps: an arrow trap hurts, a croaking trap makes watchers notice, any other type is a lucky day")
{
    BlankWorld w;
    Walker v;
    Item arrow = trap(0);
    const int hp = v.c->a_hp;

    CHECK(step(v.c, arrow) == 0);
    CHECK(v.c->a_hp < hp);
    CHECK(has(v.heard(), "You feel a sudden pain!"));

    Item croak = trap(1);

    Npc guard = make_npc({.name = "Guard", .x = ARENA_X + 2}).as_npc();

    guard->any.group = 4;
    guard->npc.special_sub = NSS_FLAME;
    croak->x = ARENA_X + 1; /* beside them */
    croak->y = ARENA_Y;
    step(v.c, croak);
    tick(2);
    CHECK(has(v.heard(), "You hear a loud croaking noise!"));
    CHECK(guard.has_enemy(v.c)); /* one who watches over the trap hears it */

    Item lucky = trap(9);
    const int hp2 = v.c->a_hp;

    step(v.c, lucky);
    CHECK(has(v.heard(), "Phew. Must be your lucky day today."));
    CHECK(v.c->a_hp == hp2);
}

TEST_CASE("traps: a timed trap is lit while it is on, and stepping off puts it out")
{
    BlankWorld w;
    Walker v;
    Item t = trap(9);

    t->duration = 50;
    t->light[0] = 0;
    t->light[1] = 5;
    step(v.c, t);
    CHECK(t->active == 50u);
    CHECK(Tile::at(t->x, t->y)->light == 5);
    item_kind(IDR_TRAP).step_off(v.c, t);
    CHECK(t->active == 0u);
    CHECK(Tile::at(t->x, t->y)->light == 0);
    item_kind(IDR_TRAP).step_off(v.c, t); /* already off */
    CHECK(Tile::at(t->x, t->y)->light == 0);
}

TEST_CASE("traps: an acid trap eats the worn item it hits, or only burns the skin where nothing is worn")
{
    int eaten = 0, skin = 0;

    for (int round = 0; round < 40 && (eaten == 0 || skin == 0); round++) {
        BlankWorld w;
        Walker v;
        Item t = trap(2);
        Item cap = carry_item(v.c, Carried::worn, WN_HEAD, {.name = "cap"});
        const int hp = v.c->a_hp;

        for (int n = 0; n < round; n++) {
            (void)RANDOM(12);
        }
        step(v.c, t);
        const std::string text = v.heard();

        if (cap->used == USE_EMPTY) {
            eaten++;
            CHECK(has(text, "You triggered an acid attack. Your cap desintegrated."));
            CHECK(v.c->worn[WN_HEAD] == 0u);
            CHECK(v.c->a_hp == hp);
        } else {
            skin++;
            CHECK(has(text, "You triggered an acid attack, but it hit only your skin."));
            CHECK(v.c->a_hp < hp);
        }
    }
    CHECK(eaten > 0);
    CHECK(skin > 0);
}

TEST_CASE("traps: a trap linked to an item that is on or has data does nothing, one linked to a quiet item works")
{
    BlankWorld w;
    Walker v;
    Item target = make_item({.name = "target", .x = 30, .y = 30});
    Item t = trap(2, 30 + 30 * MAPX);

    target->active = 1;
    step(v.c, t);
    CHECK(has(v.heard(), "You stepped on a trap, but nothing happened!"));
    target->active = 0;
    target->data[0] = 5;
    step(v.c, t);
    CHECK(has(v.heard(), "You stepped on a trap, but nothing happened!"));
    target->data[0] = 0;
    step(v.c, t);
    CHECK(has(v.heard(), "acid attack"));

    Item gone = trap(2, 40 + 40 * MAPX); /* nothing lies there */

    step(v.c, gone);
    CHECK(has(v.heard(), "You stepped on a trap, but nothing happened!"));
}

TEST_CASE("traps: the two summoning traps call up a monster that attacks the walker")
{
    for (int type : {3, 4}) {
        BlankWorld w;
        Walker v;
        Item t = trap(type);

        define_char_template(type == 3 ? 323 : 324, {.name = "Ambusher"});
        INFO(type);
        step(v.c, t);
        int found = 0;

        for (Character m : Character::all()) {
            if (m->used == USE_ACTIVE && m->temp == (type == 3 ? 323 : 324)) {
                found++;
                CHECK(m->attack_cn == v.c.nr());
            }
        }
        CHECK(found == 1);
    }
}
