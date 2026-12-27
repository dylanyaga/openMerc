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
 * What a look sends (game/characters/look.cpp, depot.cpp): the look window's
 * values, and the slots of a shop, a body or the depot with their prices.
 * Who may look at whom and what the chat says is in test_inventory_rules.cpp.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "app/game.h"
#include "game/characters/depot.h"
#include "game/characters/shop.h"

#include "fixture.h"
#include "client_player.h"

namespace {

/* what one look sent: the window and the slots, if any */
struct Look {
    int windows = 0;
    merc_LookAt at = merc_LookAt_init_zero;
    std::vector<merc_LookSlot> slots;
};

Look read_look(Listener &ear)
{
    Look l;

    for (const merc_Envelope &e : messages(ear)) {
        if (e.which_body == merc_Envelope_look_at_tag) {
            l.windows++;
            l.at = e.body.look_at;
        } else if (e.which_body == merc_Envelope_look_slots_tag) {
            CHECK(e.body.look_slots.first == l.slots.size()); /* one part after the other */
            for (unsigned k = 0; k < e.body.look_slots.slot_count; k++) {
                l.slots.push_back(e.body.look_slots.slot[k]);
            }
        }
    }
    return l;
}

/* a player who looks at somebody beside him */
struct Viewing {
    BlankWorld w;
    ClientPlayer me{{.name = "Ann"}};
    Character c = me.c, co;

    explicit Viewing(const CharSpec &spec) : co(make_npc(spec))
    {
        co->sprite = 4321;
        co->points_tot = 98765;
        co->hp[ST_TOTAL] = 200;
        co->end[ST_TOTAL] = 150;
        co->mana[ST_TOTAL] = 120;
        co->a_hp = 199999;
        co->a_end = 50000;
        co->a_mana = 70500;
        for (int k = 0; k < 14; k++) {
            carry_item(co, Carried::worn, k, {.sprite = 100 + k});
        }
        co->worn[5] = 0;
    }
    Look look(bool quiet = false, bool loot = false)
    {
        c.look_at(co, 0, quiet, loot);
        return read_look(me.ear);
    }
};

const CharSpec beside = {.name = "A name of twenty let", .x = ARENA_X + 1, .y = ARENA_Y};

} // namespace

TEST_CASE("a look: the window shows who it is, what he wears and how he is")
{
    Viewing v(beside);

    for (bool quiet : {false, true}) {
        INFO("quiet ", quiet);
        const Look l = v.look(quiet);
        CHECK(l.windows == 1);
        CHECK(l.slots.empty());
        CHECK(l.at.cn == (unsigned)v.co.nr());
        CHECK(l.at.id == (unsigned)(unsigned short)v.co.identity());
        CHECK(std::string(l.at.name) == "A name of twent"); /* 15 letters */
        CHECK(l.at.sprite == 4321u);
        CHECK(l.at.points == 98765u);
        CHECK(l.at.hp == 200u);
        CHECK(l.at.end == 150u);
        CHECK(l.at.mana == 120u);
        CHECK(l.at.a_hp == (unsigned)from_milli(199999));
        CHECK(l.at.a_end == 50u);
        CHECK(l.at.a_mana == (unsigned)from_milli(70500));
        CHECK(l.at.quiet == quiet);
        CHECK_FALSE(l.at.depot);
        CHECK_FALSE(l.at.extended);
        CHECK(l.at.pl_price == 0u);
        REQUIRE(l.at.worn_count == 14);
        for (int k = 0; k < 14; k++) {
            CHECK(l.at.worn[k] == (k == 5 ? 0u : 100u + (unsigned)k));
        }
    }
}

TEST_CASE("a look: of one made out badly the clothes are not told and the values only about, by up to half")
{
    Viewing v({.name = "Far", .x = ARENA_X + 12, .y = ARENA_Y});

    v.c->skill[SK_PERCEPT][ST_TOTAL] = 10;
    REQUIRE(v.c.sees(v.co) > 75);
    for (int seed = 1; seed <= 40; seed++) {
        INFO("seed ", seed);
        srandom(seed);
        const int hp = 100 - RANDOM(201), end = 75 - RANDOM(151), mana = 60 - RANDOM(121);
        srandom(seed);
        const Look l = v.look(true);
        REQUIRE(l.windows == 1);
        for (int k = 0; k < 14; k++) {
            CHECK(l.at.worn[k] == (unsigned)game().sprites.number(Picture::unseen_place));
        }
        CHECK((int)l.at.hp == 200 + hp);
        CHECK((int)l.at.end == 150 + end);
        CHECK((int)l.at.mana == 120 + mana);
        CHECK((int)l.at.a_hp == max(0, from_milli(199999) + hp)); /* never below nothing */
        CHECK((int)l.at.a_end == max(0, 50 + end));
        CHECK((int)l.at.a_mana == max(0, from_milli(70500) + mana));
    }
    /* two tiles make the difference: from 76 on he is made out badly */
    v.c->skill[SK_PERCEPT][ST_TOTAL] = 34;
    v.co->mode = 0;
    v.co->skill[SK_STEALTH][ST_TOTAL] = 0;
    for (auto [away, clear] : {std::pair{11, true}, {12, false}}) { /* 121 - 68 = 53, 144 - 68 = 76 */
        game().map.remove(v.co);
        v.co->x = v.co->tox = (short)(ARENA_X + away);
        Tile::at(v.co->x, ARENA_Y)->ch = (unsigned)v.co.nr();
        std::set<unsigned> hps;
        for (int look = 0; look < 20; look++) {
            const Look l = v.look(true);
            CHECK((l.at.worn[0] != (unsigned)game().sprites.number(Picture::unseen_place)) == clear);
            hps.insert(l.at.hp);
        }
        CHECK((hps == std::set<unsigned>{200u}) == clear);
    }
}

TEST_CASE("a look: a merchant's wares come with what he asks for them, and what he pays for the thing in one's hand")
{
    CharSpec spec = beside;
    spec.flags = CF_MERCHANT;
    Viewing v(spec);

    v.c->skill[SK_BARTER][ST_TOTAL] = 50;
    Item first = carry_item(v.co, Carried::pack, 0, {.value = 1000, .sprite = 11});
    Item last = carry_item(v.co, Carried::pack, MAXINV - 1, {.value = 50, .sprite = 12});
    v.co->gold = 5000;
    carry_item(v.co, Carried::hand, 0, {.sprite = 13});
    Look l = v.look();
    CHECK(l.windows == 1);
    CHECK(l.at.extended);
    CHECK(l.at.pl_price == 0u);
    REQUIRE(l.slots.size() == (size_t)MAXSHOP);
    for (int n = 0; n < MAXSHOP; n++) {
        INFO("slot ", n);
        const unsigned sprite = n == 0            ? 11
                                : n == MAXINV - 1 ? 12
                                                  : 0; /* what he wears, holds and owns is not for sale */
        const unsigned price = n == 0 ? Shop::barter(v.c, 1000, 1) : n == MAXINV - 1 ? Shop::barter(v.c, 50, 1) : 0;
        CHECK(l.slots[(size_t)n].sprite == sprite);
        CHECK(l.slots[(size_t)n].price == price);
    }
    carry_item(v.c, Carried::hand, 0, {.value = 700});
    CHECK(v.look().at.pl_price == (unsigned)Shop::barter(v.c, 700, 0));
    CHECK_FALSE(v.look(true).at.extended); /* the client's own look opens no shop */
    CHECK(first->value + last->value == 1050u);
}

TEST_CASE("a look: into a body: all it carries, wears and holds, for nothing, and its gold as a heap")
{
    const struct {
        int gold;
        std::optional<Picture> heap;
    } heaps[] = {{0, {}},
                 {1, Picture::silver_1},
                 {9, Picture::silver_1},
                 {10, Picture::silver_10},
                 {99, Picture::silver_10},
                 {100, Picture::gold_1},
                 {999, Picture::gold_1},
                 {1000, Picture::gold_10},
                 {9999, Picture::gold_10},
                 {10000, Picture::gold_100},
                 {99999, Picture::gold_100},
                 {100000, Picture::gold_1000},
                 {999999, Picture::gold_1000},
                 {1000000, Picture::gold_10000}};
    CharSpec spec = beside;
    spec.flags = CF_BODY;
    Viewing v(spec);

    carry_item(v.co, Carried::pack, 7, {.value = 1000, .sprite = 11});
    carry_item(v.co, Carried::worn, MAXWORN - 1, {.sprite = 12});
    carry_item(v.co, Carried::hand, 0, {.sprite = 13});
    carry_item(v.c, Carried::hand, 0, {.value = 700});
    CHECK(v.look(false, false).windows == 0); /* only to loot it */
    for (const auto &h : heaps) {
        INFO("gold ", h.gold);
        v.co->gold = h.gold;
        const Look l = v.look(false, true);
        REQUIRE(l.windows == 1);
        CHECK(l.at.extended);
        CHECK(l.at.pl_price == 0u);
        REQUIRE(l.slots.size() == (size_t)MAXSHOP);
        for (int n = 0; n < MAXSHOP; n++) {
            unsigned want = 0;
            if (n == 7) {
                want = 11;
            } else if (n >= MAXINV && n < MAXINV + 14 && n != MAXINV + 5) {
                want = 100 + (unsigned)(n - MAXINV);
            } else if (n == MAXINV + MAXWORN - 1) {
                want = 12;
            } else if (n == MAXINV + MAXWORN) {
                want = 13;
            } else if (n == MAXINV + MAXWORN + 1) {
                want = h.heap ? (unsigned)game().sprites.number(*h.heap) : 0;
            }
            INFO("slot ", n);
            CHECK(l.slots[(size_t)n].sprite == want);
            CHECK(l.slots[(size_t)n].price == 0u);
        }
    }
}

TEST_CASE("the depot's window: the owner's own values, each thing with its rent for a second, and the rent of what he "
          "holds")
{
    BlankWorld w;
    ClientPlayer me({.name = "Ann", .hp = 80, .end = 70, .mana = 60});
    Character c = me.c;
    Item first = carry_item(c, Carried::pack, 0, {.value = 16000, .sprite = 11});
    Item last = carry_item(c, Carried::pack, 1, {.value = 3200, .sprite = 12});

    c->item[0] = c->item[1] = 0;
    c->depot[0] = (unsigned)first.nr();
    c->depot[MAXDEPOT - 1] = (unsigned)last.nr();
    c->sprite = 4321;
    c->points_tot = 55;
    c->a_hp = 40000;
    c->a_end = 30000;
    c->a_mana = 20000;
    Tile::at(c->x, c->y)->flags = MF_BANK;
    for (bool holds : {false, true}) {
        INFO("holds something ", holds);
        if (holds) {
            carry_item(c, Carried::hand, 0, {.value = 32000});
        }
        Depot(c).show(c);
        const Look l = read_look(me.ear);
        CHECK(l.windows == 1);
        CHECK(l.at.depot);
        CHECK(l.at.extended);
        CHECK(l.at.cn == (unsigned)c.nr());
        CHECK(l.at.id == (unsigned)(unsigned short)c.identity());
        CHECK(std::string(l.at.name) == "Ann");
        CHECK(l.at.sprite == 4321u);
        CHECK(l.at.points == 55u);
        CHECK(l.at.hp == (unsigned)c->hp[ST_TOTAL]);
        CHECK(l.at.end == (unsigned)c->end[ST_TOTAL]);
        CHECK(l.at.mana == (unsigned)c->mana[ST_TOTAL]);
        CHECK(l.at.a_hp == 40u);
        CHECK(l.at.a_end == 30u);
        CHECK(l.at.a_mana == 20u);
        REQUIRE(l.at.worn_count == 14);
        for (int k = 0; k < 14; k++) {
            CHECK(l.at.worn[k] == (unsigned)game().sprites.number(Picture::unseen_place));
        }
        CHECK(l.at.pl_price == (holds ? (unsigned)TICKS * 21 : 0u));
        REQUIRE(l.slots.size() == (size_t)MAXDEPOT);
        for (int n = 0; n < MAXDEPOT; n++) {
            INFO("slot ", n);
            CHECK(l.slots[(size_t)n].sprite == (n == 0 ? 11u : n == MAXDEPOT - 1 ? 12u : 0u));
            CHECK(l.slots[(size_t)n].price == (n == 0 ? TICKS * 11u : n == MAXDEPOT - 1 ? TICKS * 3u : 0u));
        }
    }
}
