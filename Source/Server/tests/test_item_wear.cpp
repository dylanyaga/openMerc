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
 * Items being used and used up (game/items/item_use.cpp, item_tick.cpp):
 * switching one on and off, drinking or eating one, a spell out of an item,
 * wearing down by blows and by age, step by step, on the body, in the hand
 * and in the backpack, and ice that melts.
 */
#include "testutil.h"

#include <functional>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/effects.h"
#include "core/helper.h"
#include "Common/itemdrivers.h"
#include "core/numbers.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "game/npc/driver.h"

#include "fixture.h"
#include "client_player.h"

namespace {

/* a player with an ear, and one item of his or on the ground beside him */
struct User {
    BlankWorld w;
    ClientPlayer me{{.name = "Ann"}};
    Character c = me.c;
    static constexpr int X = ARENA_X + 1, Y = ARENA_Y;

    Item ground(unsigned long long flags, int driver = 0)
    {
        return make_item({.name = "thing", .flags = flags, .driver = driver, .x = X, .y = Y});
    }
    Item held(unsigned long long flags = 0, int driver = 0)
    {
        return carry_item(c, Carried::pack, 0, {.name = "thing", .flags = flags, .driver = driver});
    }
    /* he uses it; how it went (ERR_NONE: nothing was said about it) */
    int use(Item it, bool carried)
    {
        c->cerrno = ERR_NONE;
        c->flags &= ~CF_UPDATE;
        it->flags &= ~IF_UPDATE;
        it.use(c, carried);
        return c->cerrno;
    }
    std::string heard()
    {
        return all_told(me.ear);
    }
};

int light_there()
{
    return Tile::at(User::X, User::Y)->light;
}

} // namespace

/* ---- using ---- */

TEST_CASE("using: a thing on the ground is switched on and off with its light, if it can be")
{
    User u;
    const int dark = light_there();
    Item it = u.ground(IF_USE);

    it->duration = 50;
    it->light[1] = 60;
    CHECK(u.use(it, false) == ERR_FAILED); /* it has no switch */
    CHECK(it->active == 0);
    it->flags |= IF_USEACTIVATE;
    CHECK(u.use(it, false) == ERR_SUCCESS);
    CHECK(it->active == 50);
    CHECK(light_there() == dark + 60);
    CHECK_FALSE(it.has(IF_UPDATE));
    CHECK(u.use(it, false) == ERR_FAILED); /* on, and cannot be switched off */
    CHECK(it->active == 50);
    it->flags |= IF_USEDEACTIVATE;
    CHECK(u.use(it, false) == ERR_SUCCESS);
    CHECK(it->active == 0);
    CHECK(light_there() == dark);
}

TEST_CASE("using: a carried thing is switched too, its picture and its bearer's values are looked at again")
{
    User u;
    Item it = u.held(IF_USE | IF_USEACTIVATE | IF_USEDEACTIVATE);
    const int dark = light_there();

    it->duration = 50;
    it->light[1] = 60;
    for (unsigned active : {50u, 0u}) {
        CHECK(u.use(it, true) == ERR_NONE);
        CHECK(it->active == active);
        CHECK(it.has(IF_UPDATE));
        CHECK(u.c.has(CF_UPDATE));
        CHECK(light_there() == dark); /* (the bearer's light comes with his values) */
    }
}

TEST_CASE("using: not a thing that is not for use, that somebody stands on or comes to, nor by a builder")
{
    User u;
    Item it = u.ground(IF_USEACTIVATE);
    Tile t = Tile::at(User::X, User::Y);
    auto works = [&] {
        it->active = 0;
        const bool well = u.use(it, false) == ERR_SUCCESS;
        CHECK(well == (it->active != 0));
        return well;
    };

    it->duration = 50;
    CHECK_FALSE(works());
    it->flags |= IF_USE;
    CHECK(works());
    Character other = make_npc({.name = "Rat", .x = ARENA_X + 5, .y = ARENA_Y});
    t->ch = (unsigned)other.nr();
    CHECK_FALSE(works());
    t->ch = 0;
    t->to_ch = (unsigned)other.nr();
    CHECK_FALSE(works());
    t->to_ch = 0;
    u.c->flags |= CF_BUILDMODE;
    CHECK_FALSE(works());
    CHECK(u.c->cerrno == ERR_NONE);
    u.c->flags &= ~(unsigned long long)CF_BUILDMODE;
    CHECK(works());
}

TEST_CASE("using: what its kind does comes first; when that fails nothing else happens")
{
    User u;
    /* a coin turns: its kind succeeds. A lock pick cannot be used by itself: it fails */
    Item coin = u.ground(IF_USE | IF_USESPECIAL | IF_USEACTIVATE, IDR_BSCOIN);

    coin->duration = 50;
    CHECK(u.use(coin, false) == ERR_SUCCESS);
    CHECK(CoinData(coin).rotation() == 1);
    CHECK(coin->active == 50);
    CHECK(u.c.has(CF_UPDATE));
    CHECK(u.use(coin, false) == ERR_SUCCESS); /* turned again, though it stays on */
    CHECK(CoinData(coin).rotation() == 2);

    Tile::at(User::X, User::Y)->it = 0;
    Item pick = u.ground(IF_USE | IF_USESPECIAL | IF_USEACTIVATE, IDR_LOCKPICK);
    pick->duration = 50;
    CHECK(u.use(pick, false) == ERR_FAILED);
    CHECK(pick->active == 0);
    Item own = u.held(IF_USE | IF_USESPECIAL | IF_USEACTIVATE, IDR_LOCKPICK);
    own->duration = 50;
    CHECK(u.use(own, true) == ERR_NONE);
    CHECK(own->active == 0);
}

TEST_CASE("using: the game itself only lets the kind act, and needs no mark for use")
{
    User u;
    Item door = u.ground(IF_USESPECIAL | IF_USEACTIVATE | IF_MOVEBLOCK, IDR_DOOR);

    door->duration = 50;
    door.use(Character(), false);
    CHECK_FALSE(door.has(IF_MOVEBLOCK));
    CHECK(door->active == 0);
    Item().use(u.c, false); /* no item: nothing */
    door->active = 1;
    door.use(Character(MAXCHARS), false); /* no character there can be: nothing either */
    CHECK_FALSE(door.has(IF_MOVEBLOCK));
}

/* ---- using up ---- */

TEST_CASE("using up: a potion gives its powers and is gone; what it takes stops at nothing")
{
    User u;

    for (auto [gives, left] : {std::pair{20, 60000}, {-15, 25000}, {-60, 0}}) {
        INFO("gives ", gives);
        Item it = u.held(IF_USE | IF_USEDESTROY);
        it->end[IB_WORN] = it->mana[IB_WORN] = (short)gives;
        it->hp[IB_WORN] = (short)(gives < -40 ? 0 : gives);
        u.c->a_hp = u.c->a_end = u.c->a_mana = 40000;
        CHECK(has(logged([&] { u.use(it, true); }), "Used thing"));
        CHECK(u.c->a_hp == (gives < -40 ? 40000 : left));
        CHECK(u.c->a_end == left);
        CHECK(u.c->a_mana == left);
        CHECK(it->used == USE_EMPTY);
        CHECK(u.c->item[0] == 0);
        CHECK(u.c.has(CF_UPDATE));
        CHECK(u.c->spell[0] == 0);
    }
}

TEST_CASE("using up: only what is carried, and only by who has the rank for it")
{
    User u;
    Item it = u.ground(IF_USE | IF_USEDESTROY);

    u.use(it, false);
    CHECK(it->used == USE_ACTIVE);
    Item own = u.held(IF_USE | IF_USEDESTROY);
    const int rank = u.c.rank();
    own->min_rank = (signed char)(rank + 1);
    u.use(own, true);
    CHECK(own->used == USE_ACTIVE);
    CHECK(u.heard() == "You're not experienced enough to use this.\n");
    own->min_rank = (signed char)rank;
    u.use(own, true);
    CHECK(own->used == USE_EMPTY);
}

TEST_CASE("using up: poison kills who has less than half a hitpoint left")
{
    for (int hp : {30500, 30499, 20000}) {
        INFO("hitpoints ", hp);
        User u;
        ClientPlayer other({.name = "Bob", .x = ARENA_X + 3, .y = ARENA_Y}, MAXPLAYER - 2);
        Item it = u.held(IF_USE | IF_USEDESTROY);
        const bool dies = hp < 30500;

        copy_text(it->reference, "a poison");
        it->hp[IB_WORN] = -30;
        u.c->a_hp = hp;
        u.c->temple_x = u.c->temple_y = 700;
        u.use(it, true);
        CHECK(has(u.heard(), "You were killed by a poison.\n") == dies);
        CHECK(has(all_told(other.ear), "Ann was killed by a poison.\n") == dies);
        CHECK(u.c->x == (dies ? 700 : ARENA_X));
    }
}

TEST_CASE("a spell out of an item: it has the item's active values and its time, and its own picture or the usual one")
{
    for (bool own_look : {false, true}) {
        INFO("own look ", own_look);
        User u;
        define_item_template(IT_BLANK, {.name = "blank"});
        Item it = u.held(IF_USE | IF_USEDESTROY);

        it->duration = 777;
        it->power = 12;
        it->armor[1] = 3;
        it->weapon[1] = 4;
        it->hp[IB_ACTIVE] = 5;
        it->end[IB_ACTIVE] = 6;
        it->mana[IB_ACTIVE] = 7;
        it->attrib[MAXATTRIB - 1][IB_ACTIVE] = 8;
        it->skill[MAXSKILL - 1][IB_ACTIVE] = 9;
        it->attrib[0][IB_WORN] = 66;
        it->sprite_override = 1234;
        if (own_look) {
            WeaponData(it).set_spellsprite(88);
            WeaponData(it).set_spelltemp(SK_BLESS);
        }
        u.use(it, true);
        REQUIRE(u.c->spell[0] != 0);
        Item spell(u.c->spell[0]);
        CHECK(std::string(spell->name) == "thing");
        CHECK(spell.has(IF_SPELL));
        CHECK(spell->active == 777u);
        CHECK(spell->duration == 777u);
        CHECK(spell->power == 12u);
        CHECK(spell->armor[1] == 3);
        CHECK(spell->weapon[1] == 4);
        CHECK(spell->hp[IB_ACTIVE] == 5);
        CHECK(spell->end[IB_ACTIVE] == 6);
        CHECK(spell->mana[IB_ACTIVE] == 7);
        CHECK(spell->attrib[MAXATTRIB - 1][IB_ACTIVE] == 8);
        CHECK(spell->skill[MAXSKILL - 1][IB_ACTIVE] == 9);
        CHECK(spell->attrib[0][IB_WORN] == 0);
        CHECK(spell->sprite_override == 1234);
        CHECK(spell->sprite[1] == (own_look ? 88 : 93));
        CHECK(spell->temp == (own_look ? SK_BLESS : SK_ITEMSPELL));
        CHECK(u.heard() == "You feel changed.\n");
    }
}

TEST_CASE("a spell out of an item: none without magic, and none that a stronger one of its kind keeps off")
{
    User u;
    define_item_template(IT_BLANK, {.name = "blank"});

    u.c->flags |= CF_NOMAGIC;
    Item it = u.held(IF_USE | IF_USEDESTROY);
    it->duration = 5000;
    u.use(it, true);
    CHECK(u.c->spell[0] == 0);
    CHECK(u.heard() == "The magic didn't work! Must be external influences.\n");

    u.c->flags &= ~(unsigned long long)CF_NOMAGIC;
    for (unsigned power : {20u, 10u}) {
        Item potion = u.held(IF_USE | IF_USEDESTROY);
        potion->duration = 5000;
        potion->power = power;
        u.use(potion, true);
    }
    CHECK(Item(u.c->spell[0])->power == 20u);
    CHECK(u.heard() == "You feel changed.\nMagical interference neutralised the thing's effect.\n");
}

/* ---- a step down ---- */

TEST_CASE("wearing down: one step when its age or its damage goes beyond the limit; it loses half its value")
{
    BlankWorld w;
    const struct {
        const char *name;
        int active;
        unsigned max_age[2], age[2], max_damage, damage;
        bool steps;
    } rows[] = {{"no limits", 0, {0, 0}, {500, 500}, 0, 500, false},
                {"at its age", 0, {100, 0}, {100, 0}, 0, 0, false},
                {"past its age", 0, {100, 0}, {101, 0}, 0, 0, true},
                {"past the other age", 0, {100, 50}, {0, 99}, 0, 0, false},
                {"past its age, switched on", 1, {0, 50}, {0, 51}, 0, 0, true},
                {"at its damage", 0, {0, 0}, {0, 0}, 100, 100, false},
                {"past its damage", 0, {0, 0}, {0, 0}, 100, 101, true}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        Item it = make_item(
                {.name = "thing", .value = 1001, .sprite = 10, .sprite_active = 20, .x = ARENA_X + 1, .y = ARENA_Y});
        it->active = (unsigned)r.active;
        for (int n = 0; n < 2; n++) {
            it->max_age[n] = r.max_age[n];
            it->current_age[n] = r.age[n];
        }
        it->max_damage = r.max_damage;
        it->current_damage = r.damage;
        CHECK((item_age(it.nr()) != 0) == r.steps);
        CHECK(it->damage_state == r.steps);
        CHECK(it->value == (r.steps ? 500u : 1001u));
        CHECK(it.has(IF_UPDATE) == r.steps);
        if (r.steps) {
            CHECK(it->current_damage == 0);
            CHECK(it->current_age[0] == 0);
            CHECK(it->current_age[1] == 0);
        }
        CHECK(it->sprite[0] == 10 + (r.steps && r.max_age[0] ? 1 : 0)); /* only what ages looks older */
        CHECK(it->sprite[1] == 20 + (r.steps && r.max_age[1] ? 1 : 0));
        Tile::at(ARENA_X + 1, ARENA_Y)->it = 0;
        it->used = USE_EMPTY;
    }
}

TEST_CASE(
        "wearing down: from the second step on armor loses a point and a weapon two, but never the last ones too early")
{
    BlankWorld w;
    /* by the step it comes to: what is left of 1..8 points of armor and of weapon */
    const struct {
        int state;
        std::vector<int> armor, weapon;
    } rows[] = {{1, {1, 2, 3, 4, 5, 6, 7, 8}, {1, 2, 3, 4, 5, 6, 7, 8}},
                {2, {1, 2, 2, 3, 4, 5, 6, 7}, {1, 2, 3, 4, 3, 4, 5, 6}},
                {3, {1, 1, 2, 3, 4, 5, 6, 7}, {1, 2, 1, 2, 3, 4, 5, 6}},
                {4, {0, 1, 2, 3, 4, 5, 6, 7}, {0, 0, 1, 2, 3, 4, 5, 6}},
                {5, {0, 1, 2, 3, 4, 5, 6, 7}, {0, 0, 1, 2, 3, 4, 5, 6}}};

    for (const auto &r : rows) {
        for (int points = 1; points <= 8; points++) {
            for (int set : {0, 1}) {
                INFO("step ", r.state, " points ", points, " set ", set);
                Item it = make_item({.x = ARENA_X + 1, .y = ARENA_Y});
                it->damage_state = (unsigned char)(r.state - 1);
                it->max_damage = 1;
                it->current_damage = 2;
                it->armor[set] = it->weapon[set] = (short)points;
                item_age(it.nr());
                CHECK(it->armor[set] == r.armor[(size_t)points - 1]);
                CHECK(it->weapon[set] == r.weapon[(size_t)points - 1]);
                CHECK(it->armor[!set] == 0);
                CHECK(it->weapon[!set] == 0);
                Tile::at(ARENA_X + 1, ARENA_Y)->it = 0;
                it->used = USE_EMPTY;
            }
        }
    }
}

TEST_CASE("wearing down: what has no age goes at once after half an hour, a lag scroll after two minutes")
{
    BlankWorld w;
    const struct {
        int temp;
        unsigned age, max_age;
        int state;
    } rows[] = {{FIXTURE_ITEM_TEMPLATE, (unsigned)minutes(30), 0, 0},
                {FIXTURE_ITEM_TEMPLATE, (unsigned)minutes(30) + 1, 0, 5},
                {FIXTURE_ITEM_TEMPLATE, (unsigned)minutes(30) + 1, 1000000, 0},
                {IT_LAGSCROLL, (unsigned)minutes(2), 0, 0},
                {IT_LAGSCROLL, (unsigned)minutes(2) + 1, 0, 5}};

    for (const auto &r : rows) {
        for (int active : {0, 1}) {
            INFO("template ", r.temp, " age ", r.age, " active ", active);
            Item it = make_item({.x = ARENA_X + 1, .y = ARENA_Y});
            it->temp = r.temp;
            it->active = (unsigned)active;
            it->current_age[active] = r.age;
            it->max_age[active] = r.max_age;
            CHECK((item_age(it.nr()) != 0) == (r.state == 5));
            CHECK(it->damage_state == r.state);
            Tile::at(ARENA_X + 1, ARENA_Y)->it = 0;
            it->used = USE_EMPTY;
        }
    }
}

/* ---- by blows ---- */

TEST_CASE("wearing down by blows: each step is told, the last one destroys it, on the body as in the hand")
{
    const char *const told_at[] = {"",
                                   "The thing you are using is showing signs of use.\n",
                                   "The thing you are using was slightly damaged.\n",
                                   "The thing you are using was damaged.\n",
                                   "The thing you are using was badly damaged.\n",
                                   "The thing you were using was destroyed.\n"};

    for (bool held : {false, true}) {
        INFO("held ", held);
        User u;
        Item it = carry_item(u.c, held ? Carried::hand : Carried::worn, WN_BODY, {.name = "thing"});
        auto hits = [&](int damage) {
            u.c->flags &= ~CF_UPDATE;
            if (held) {
                u.c.damage_held(damage);
            } else {
                u.c.damage_worn(WN_BODY, damage);
            }
        };

        hits(1000); /* it cannot wear */
        CHECK(it->current_damage == 0);
        it->max_damage = 100;
        for (int step = 1; step <= 5; step++) {
            INFO("step ", step);
            hits(100);
            CHECK(it->damage_state == step - 1);
            CHECK(u.heard().empty());
            hits(1);
            CHECK(it->damage_state == step);
            CHECK(u.heard() == told_at[step]);
            CHECK(u.c.has(CF_UPDATE) == !held); /* what he wears gives other values now */
            CHECK(it->used == (step < 5 ? USE_ACTIVE : USE_EMPTY));
        }
        CHECK(u.c->worn[WN_BODY] == 0);
        CHECK(u.c.hand().empty());
        hits(100); /* nothing there any more */
        CHECK(u.heard().empty());
    }
    User u;
    u.c.hand().hold_money(500);
    u.c.damage_held(150);
    CHECK(u.c.hand().money() == 500);
}

TEST_CASE("wearing down by blows: a weapon takes a quarter of the damage and one, armor the same on every other place "
          "two "
          "times in three")
{
    User u;
    std::vector<Item> worn;

    for (int slot = 0; slot < MAXWORN; slot++) {
        worn.push_back(carry_item(u.c, Carried::worn, slot));
        worn.back()->max_damage = 1000000;
    }
    u.c.damage_weapon(43);
    for (int slot = 0; slot < MAXWORN; slot++) {
        CHECK(worn[(size_t)slot]->current_damage == (slot == WN_RHAND ? 11u : 0u));
    }
    srandom(5);
    std::vector<bool> struck;
    for (int slot = 0; slot < MAXWORN; slot++) {
        struck.push_back(slot != WN_RHAND && slot != WN_LHAND && RANDOM(3) != 0);
    }
    worn[WN_RHAND]->current_damage = 0;
    srandom(5);
    u.c.damage_armor(43);
    for (int slot = 0; slot < MAXWORN; slot++) {
        INFO("place ", slot);
        CHECK(worn[(size_t)slot]->current_damage == (struck[(size_t)slot] ? 11u : 0u));
    }
}

/* ---- by age ---- */

namespace {

/* an item somewhere on a player that ages a tick at a time */
struct Aging : User {
    Item it;

    Aging(Carried where, unsigned long long flags, int driver = 0)
    {
        it = carry_item(c, where, 3, {.name = "thing", .flags = flags, .driver = driver});
        it->max_age[0] = it->max_age[1] = 1000000;
    }
    void age(int ticks = 1)
    {
        for (int n = 0; n < ticks; n++) {
            game().item_ticker.age_carried(c);
        }
    }
};

const char *where_name(Carried where)
{
    return where == Carried::pack ? "in your backpack" : "you are using";
}

} // namespace

TEST_CASE("getting old: an item that ages does so in the pack, on the body and in the hand, switched on or off by its "
          "marks")
{
    for (Carried where : {Carried::pack, Carried::worn, Carried::hand}) {
        for (int active : {0, 1}) {
            for (unsigned long long flag :
                 {0ull, (unsigned long long)IF_ALWAYSEXP1, (unsigned long long)IF_ALWAYSEXP2}) {
                INFO("place ", (int)where, " active ", active, " flag ", flag);
                Aging a(where, flag);
                const bool ages =
                        flag == (active ? (unsigned long long)IF_ALWAYSEXP2 : (unsigned long long)IF_ALWAYSEXP1);
                a.it->active = (unsigned)active;
                a.age(3);
                CHECK(a.it->current_age[active] == (ages ? 3u : 0u));
                CHECK(a.it->current_age[!active] == 0u);
                a.c->flags |= CF_BUILDMODE;
                a.age();
                CHECK(a.it->current_age[active] == (ages ? 3u : 0u));
            }
        }
    }
}

TEST_CASE("getting old: light ages what does not like it, twice as much as it is bright, up to 250")
{
    for (Carried where : {Carried::pack, Carried::worn, Carried::hand}) {
        INFO("place ", (int)where);
        Aging a(where, IF_ALWAYSEXP1 | IF_ALWAYSEXP2 | IF_LIGHTAGE);
        for (int active : {0, 1}) {
            a.it->active = (unsigned)active;
            for (auto [light, years] : {std::pair{0, 1}, {1, 3}, {100, 201}, {250, 501}, {251, 501}}) {
                INFO("light ", light);
                Tile::at(a.c->x, a.c->y)->light = (short)light;
                a.it->current_age[active] = 0;
                a.age();
                CHECK(a.it->current_age[active] == (unsigned)years);
            }
        }
    }
}

TEST_CASE("getting old: each step is told with where it is; after the fifth it is gone")
{
    const char *const usual[] = {" is showing signs of age.\n", " is getting fairly old.\n", " is getting old.\n",
                                 " is getting very old and battered.\n",
                                 " was so old and battered that it finally vanished.\n"};
    const char *const ice[] = {" is beginning to melt.\n", " is melting fairly rapidly.\n",
                               " is melting down as you look and dripping water everywhere.\n",
                               " has melted down to a small icy lump and large puddles of water.\n",
                               " has completely melted away, leaving you all wet.\n"};

    for (int driver : {0, (int)IDR_ICE}) {
        for (Carried where : {Carried::pack, Carried::worn, Carried::hand}) {
            INFO("driver ", driver, " place ", (int)where);
            Aging a(where, IF_ALWAYSEXP1, driver);
            a.it->max_age[0] = 1;
            for (int step = 1; step <= 5; step++) {
                INFO("step ", step);
                a.it->current_age[0] = 1;
                a.c->flags &= ~CF_UPDATE;
                while (a.it->damage_state < step && a.it->used == USE_ACTIVE) {
                    a.age();
                }
                const std::string place = step == 5 && where != Carried::pack ? "you were using" : where_name(where);
                CHECK(a.heard() == "The thing " + place + (driver ? ice : usual)[step - 1]);
                CHECK(a.c.has(CF_UPDATE));
            }
            CHECK(a.it->used == USE_EMPTY);
            CHECK(a.c->item[3] == 0);
            CHECK(a.c->worn[3] == 0);
            CHECK(a.c.hand().empty());
        }
    }
}

TEST_CASE("getting old: the last two steps are told in red, the others in green")
{
    Aging a(Carried::worn, IF_ALWAYSEXP1);

    a.it->max_age[0] = 1;
    for (int step = 1; step <= 5; step++) {
        a.it->current_age[0] = 1;
        a.age();
        const std::vector<merc_Envelope> all = messages(a.me.ear);
        REQUIRE(all.size() == 1);
        CHECK(all[0].body.log.font == (step < 4 ? 1u : 0u));
    }
}

TEST_CASE("getting old: ice melts four times as slowly in the backpack")
{
    for (Carried where : {Carried::pack, Carried::worn, Carried::hand}) {
        INFO("place ", (int)where);
        Aging a(where, IF_ALWAYSEXP1, IDR_ICE);
        a.age(40);
        CHECK(a.it->current_age[0] == (where == Carried::pack ? 10u : 40u));
    }
}

/* ---- what lies on the ground (the item ticker) ---- */

namespace {

/* once round the whole map, which is what an item waits for between two visits */
void one_round()
{
    const int rows = 4; /* a tick */

    for (int t = 0; t < MAPY / rows; t++) {
        game().item_ticker.tick();
    }
}
const int round_ticks = MAPY / 4;

} // namespace

TEST_CASE("on the ground: what is on goes off when its time is over, and its light with it")
{
    User u;
    Item it = u.ground(IF_USE);
    const int dark = light_there();

    it->light[1] = 60;
    it->active = (unsigned)(2 * round_ticks + 1);
    game().map.add_light(User::X, User::Y, 60);
    one_round();
    CHECK(it->active == (unsigned)round_ticks + 1);
    one_round();
    CHECK(it->active == 1u);
    CHECK(light_there() == dark + 60);
    one_round();
    CHECK(it->active == 0u);
    CHECK(light_there() == dark);
    it->active = 0xffffffff; /* for ever */
    one_round();
    CHECK(it->active == 0xffffffff);
}

TEST_CASE("on the ground: nothing goes off or on by itself while somebody stands there or comes")
{
    for (bool coming : {false, true}) {
        INFO("somebody ", coming ? "comes" : "stands");
        User u;
        Item it = u.ground(IF_USE);
        Character other = make_player({.name = "Bob", .x = User::X + 1, .y = User::Y});
        auto there = [&](bool yes) {
            Tile t = Tile::at(User::X, User::Y);
            Tile::at(other->x, other->y)->ch = 0;
            other->x = other->tox = (short)(yes && !coming ? User::X : User::X + 1);
            other->tox = (short)(yes ? User::X : User::X + 1);
            Tile::at(other->x, other->y)->ch = (unsigned)other.nr();
            t->to_ch = yes && coming ? (unsigned)other.nr() : 0;
        };

        it->duration = 5000;
        it->active = 1;
        there(true);
        one_round();
        CHECK(it->active == 1u);
        there(false);
        one_round();
        CHECK(it->active == 0u);
        it->flags |= IF_REACTIVATE; /* goes on by itself when it is off */
        there(true);
        one_round();
        CHECK(it->active == 0u);
        there(false);
        one_round();
        CHECK(it->active == 5000u - (unsigned)round_ticks);
    }
}

TEST_CASE("on the ground: what goes on again by itself lights up again")
{
    User u;
    Item it = u.ground(IF_USE | IF_REACTIVATE);
    const int dark = light_there();

    it->light[0] = 10;
    it->light[1] = 60;
    it->duration = 5000;
    game().map.add_light(User::X, User::Y, 10);
    one_round();
    CHECK(it->active != 0u);
    CHECK(light_there() == dark + 60);
}

TEST_CASE("on the ground: a skull goes off only when the walls it depends on stand again, as the fast kind")
{
    User u;
    Item it = u.ground(IF_USE, IDR_CREATEITEM);
    Item wall = make_item({.name = "wall", .flags = IF_USE, .driver = IDR_MINEWALLFAST, .x = 300, .y = 300});
    auto goes_off = [&] {
        it->active = 1;
        one_round();
        return it->active == 0u;
    };

    CHECK(goes_off()); /* it depends on none */
    it->data[1] = (unsigned)XY2M(300, 300);
    CHECK(goes_off());
    wall->driver = IDR_MINEWALL;
    CHECK_FALSE(goes_off());
    Tile::at(300, 300)->it = 0;
    CHECK_FALSE(goes_off());
    it->driver = 0; /* any other thing does not care */
    CHECK(goes_off());
}

TEST_CASE("on the ground: what can be taken gets old, but not where nothing despawns, nor what is marked not to, nor "
          "traps")
{
    const struct {
        const char *what;
        unsigned long long flags;
        int driver;
        unsigned long long tile;
        bool ages;
    } rows[] = {{"a thing", IF_TAKE, 0, 0, true},
                {"a fixture", 0, 0, 0, false},
                {"where nothing despawns", IF_TAKE, 0, MF_NOEXPIRE, false},
                {"marked", IF_TAKE | IF_NOEXPIRE, 0, 0, false},
                {"a trap", IF_TAKE, IDR_TRAP, 0, false},
                {"a tombstone", 0, IDR_TOMB, MF_NOEXPIRE, true}};
    User u;

    for (const auto &r : rows) {
        for (int on : {0, 1}) {
            INFO(r.what, ", switched on ", on);
            Item it = u.ground(r.flags, r.driver);
            Tile t = Tile::at(User::X, User::Y);
            t->flags = r.tile;
            it->max_age[0] = it->max_age[1] = 1000000;
            it->active = on ? 0xffffffff : 0;
            one_round();
            CHECK(it->current_age[on] == (r.ages ? (unsigned)round_ticks : 0u));
            CHECK(it->current_age[1 - on] == 0u);
            t->it = 0;
            it->used = USE_EMPTY;
        }
    }
}

TEST_CASE("on the ground: a thing at the end of its last age is gone, and its light with it")
{
    for (int on : {0, 1}) {
        INFO("switched on ", on);
        User u;
        Item it = u.ground(IF_TAKE);
        const int dark = light_there();

        it->max_age[0] = it->max_age[1] = 1;
        it->light[0] = 20;
        it->light[1] = 60;
        it->active = on ? 0xffffffff : 0;
        it->damage_state = 3;
        game().map.add_light(User::X, User::Y, on ? 60 : 20);
        one_round();
        CHECK(it->damage_state == 4);
        CHECK(it->used == USE_ACTIVE);
        CHECK(light_there() == dark + (on ? 60 : 20));
        one_round();
        CHECK(it->used == USE_EMPTY);
        CHECK_FALSE(Tile::at(User::X, User::Y).item());
        CHECK(light_there() == dark);
    }
}

TEST_CASE("on the ground: with a tombstone goes the body and what it held, and a monster comes back after a time")
{
    constexpr int MONSTER = 100;
    const struct {
        const char *what;
        int temp;
        bool respawns;
        int least, most; /* the time until then */
    } rows[] = {{"a monster", MONSTER, true, minutes(1), minutes(2)},
                {"one that does not come back", MONSTER, false, 0, 0},
                {"nobody's kind", 0, true, 0, 0},
                {"the ratling king", CT_RATLINGKING, true, minutes(20), minutes(25)},
                {"the greenling king", CT_GREENLINGKING, true, minutes(20), minutes(25)}};

    for (const auto &r : rows) {
        INFO("row: ", r.what);
        User u;
        define_char_template(r.temp ? r.temp : MONSTER, {.name = "Rat"});
        game().world.char_templates[r.temp ? r.temp : MONSTER].x = 300;
        game().world.char_templates[r.temp ? r.temp : MONSTER].y = 310;
        Character body = make_npc({.name = "Rat", .x = 200, .y = 200});
        Item held = carry_item(body, Carried::pack), stone = u.ground(0, IDR_TOMB);
        body->temp = (unsigned short)r.temp;
        body->flags |= CF_BODY | (r.respawns ? CF_RESPAWN : 0);
        TombData(stone).set_body((unsigned)body.nr());
        stone->max_age[0] = 1;
        stone->damage_state = 4;
        const std::string log = logged(one_round);
        CHECK(stone->used == USE_EMPTY);
        CHECK(body->used == USE_EMPTY);
        CHECK(held->used == USE_EMPTY);
        const bool again = r.most != 0;
        CHECK(has(log, again ? "(Rat): YES" : "(Rat): NO"));
        REQUIRE(effects_of(FX_RESPAWNTIMER) == (again ? 1 : 0));
        for (int fx = 1; again && fx < MAXEFFECT; fx++) {
            Effect timer(fx);
            if (timer->used != USE_EMPTY && timer->type == FX_RESPAWNTIMER) {
                CHECK((int)timer->duration >= r.least);
                CHECK((int)timer->duration < r.most);
                CHECK((int)timer->data[FXD_X] == 300);
                CHECK((int)timer->data[FXD_Y] == 310);
                CHECK((int)timer->data[FXD_TEMPLATE] == r.temp);
            }
        }
    }
}

TEST_CASE("the map is put right: a tile forgets who or what is not there, comes elsewhere or is gone, and it is logged")
{
    BlankWorld w;
    Character ann = make_player({.name = "Ann", .x = 200, .y = 200});
    Item thing = make_item({.name = "thing", .flags = 0, .x = 210, .y = 200});
    Tile there = Tile::at(200, 200), next = Tile::at(201, 200), item_there = Tile::at(210, 200);

    ann->tox = 201;
    next->to_ch = (unsigned)ann.nr();
    CHECK(logged(one_round).empty()); /* all is as it should be */
    CHECK(there.character() == ann);
    CHECK((int)next->to_ch == ann.nr());
    CHECK(item_there.item() == thing);

    for (auto [dx, dy] : {std::pair{1, 0}, {0, 1}}) { /* another column, another row */
        INFO("beside: ", dx, ",", dy);
        Tile ch = Tile::at(200 + dx * 5, 200 + dy * 5), to = Tile::at(201 + dx * 5, 200 + dy * 5),
             it = Tile::at(210 + dx * 5, 200 + dy * 5);
        ch->ch = (unsigned)ann.nr();
        to->to_ch = (unsigned)ann.nr();
        it->it = (unsigned)thing.nr();
        const std::string log = logged(one_round);
        CHECK(ch->ch == 0u);
        CHECK(to->to_ch == 0u);
        CHECK(it->it == 0u);
        CHECK(has(log, "].ch reset from"));
        CHECK(has(log, "].to_ch reset from"));
        CHECK(has(log, "].it reset from"));
    }
    CHECK(there.character() == ann);
    ann->used = USE_NONACTIVE;
    thing->used = USE_EMPTY;
    logged(one_round);
    CHECK(there->ch == 0u);
    CHECK(next->to_ch == 0u);
    CHECK(item_there->it == 0u);
}
