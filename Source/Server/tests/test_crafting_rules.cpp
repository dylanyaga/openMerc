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
 * Making things (game/items/kinds/crafting.cpp): an item used with another
 * in the hand. The recipes of a book (the test writes its own: what the
 * game's recipes are is content), a necklace and its teeth, the parts of a
 * key, eyes in a collector, and what a soulstone does with things that are
 * not equipment (that is in test_crafting.cpp).
 */
#include "testutil.h"

#include <functional>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "Common/itemdrivers.h"
#include "core/numbers.h"
#include "core/ranks.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"
#include "game/world/recipes.h"

#include "fixture.h"
#include "client_player.h"

namespace {

constexpr int BASE = 900, HERB = 901, MADE = 902, OTHER = 903; /* templates of the test's own */

/* somebody with a thing to work on in his backpack, and perhaps another in his hand */
struct Crafter {
    BlankWorld w;
    ClientPlayer me{{.name = "Ann"}};
    Character c = me.c;
    Item it, held;

    explicit Crafter(int driver, int temp = BASE)
    {
        for (int t : {BASE, HERB, MADE, OTHER}) {
            define_item_template(t, {.name = t == MADE ? "result" : "part"});
        }
        it = carry_item(c, Carried::pack, 3, {.name = "base", .driver = driver});
        it->temp = temp;
    }
    void holds(int temp, int driver = 0)
    {
        held = carry_item(c, Carried::hand, 0, {.name = "ingredient", .driver = driver});
        held->temp = temp;
    }
    bool use()
    {
        return item_kind(it->driver).use(c, it) != 0;
    }
    /* what the log says of a use that works; nothing when it does not */
    std::string use_and_log()
    {
        bool used = false;
        const std::string log = logged([&] { used = use(); });

        return used ? log : "";
    }
    std::string heard()
    {
        return all_told(me.ear);
    }
    /* what he made: the thing in his backpack's first slot */
    Item made()
    {
        return Item(c->item[0]);
    }
    /* nothing has changed */
    bool untouched()
    {
        return it->used == USE_ACTIVE && c->item[3] == (unsigned)it.nr() && !c->item[0] &&
               (!held || (held->used == USE_ACTIVE && c.hand().holds(held)));
    }
};

const int book_kinds[] = {IDR_POTION, IDR_RINGPART, IDR_AMULETPART};

RecipeBook &book_of(int driver)
{
    Recipes &r = game().recipes;

    return driver == IDR_POTION ? r.potion : driver == IDR_RINGPART ? r.ring : r.amulet;
}

} // namespace

TEST_CASE("crafting: two things a recipe puts together are used up and make its result")
{
    for (int driver : book_kinds) {
        INFO("kind ", driver);
        Crafter t(driver);

        book_of(driver) = RecipeBook();
        book_of(driver).miss = "no\n";
        book_of(driver).rows = {{BASE, HERB, MADE, ""}, {OTHER, HERB, OTHER, ""}};
        t.holds(HERB);
        CHECK(has(t.use_and_log(), "Added ingredient to base"));
        CHECK(t.it->used == USE_EMPTY);
        CHECK(t.held->used == USE_EMPTY);
        CHECK(t.c.hand().empty());
        CHECK(t.c->item[3] == 0);
        REQUIRE(t.made());
        CHECK(t.made()->temp == MADE);
        CHECK(t.made()->carried == (unsigned)t.c.nr());
        CHECK(t.made().has(IF_UPDATE));
        CHECK(t.heard().empty());
    }
}

TEST_CASE("crafting: things that do not go together stay as they are; the recipe's refusal is told, else the book's")
{
    for (int driver : book_kinds) {
        for (int font : {0, 1}) {
            INFO("kind ", driver, " font ", font);
            Crafter t(driver);

            book_of(driver) = RecipeBook();
            book_of(driver).miss = "It does not mix.\n";
            book_of(driver).font = font;
            book_of(driver).rows = {{BASE, OTHER, 0, "That would explode.\n"}, {HERB, BASE, MADE, ""}};
            t.holds(OTHER);
            CHECK_FALSE(t.use());
            CHECK(t.untouched());
            CHECK(t.heard() == "That would explode.\n");
            t.held->temp = HERB; /* (a pair the wrong way round is no pair) */
            CHECK_FALSE(t.use());
            CHECK(t.untouched());
            const std::vector<merc_Envelope> all = messages(t.me.ear);
            REQUIRE(all.size() == 1);
            CHECK(std::string(all[0].body.log.text) == "It does not mix.\n");
            CHECK((int)all[0].body.log.font == font);
            book_of(driver).miss = "";
            CHECK_FALSE(t.use());
            CHECK(t.heard().empty());
        }
    }
}

TEST_CASE("crafting: with an empty hand or money in it nothing is made, and each kind says what it needs")
{
    const struct {
        int driver;
        const char *text;
    } rows[] = {{IDR_POTION, "What do you want to do with it?\n"},
                {IDR_NECKLACE, "What do you want to do with it?\n"},
                {IDR_EYECOLLECTOR, "What do you want to do with it?\n"},
                {IDR_AMULETPART, "Nothing happens.\n"},
                {IDR_LAB8KEY, "Nothing happens.\n"},
                {IDR_SOULSTONE,
                 "Try using something with the soulstone. That is, click on the stone with an item under "
                 "your cursor.\n"}};

    for (const auto &r : rows) {
        INFO("kind ", r.driver);
        Crafter t(r.driver);
        CHECK_FALSE(t.use());
        CHECK(t.heard() == r.text);
        t.c.hand().hold_money(500);
        CHECK_FALSE(t.use());
        CHECK(t.heard() == r.text);
        CHECK(t.c.hand().money() == 500);
        CHECK(t.untouched());
        CHECK(item_kind(r.driver).use(Character(), t.it) == 0);
    }
}

TEST_CASE("crafting: on the ground it is too difficult")
{
    for (int driver : {(int)IDR_POTION, (int)IDR_RINGPART, (int)IDR_AMULETPART, (int)IDR_NECKLACE, (int)IDR_LAB8KEY,
                       (int)IDR_EYECOLLECTOR, (int)IDR_SOULSTONE}) {
        INFO("kind ", driver);
        Crafter t(driver);
        t.holds(HERB);
        t.it->carried = 0;
        CHECK_FALSE(t.use());
        CHECK(t.heard() == "Too difficult to do on the ground.\n");
        CHECK(t.untouched());
    }
}

TEST_CASE("crafting: a piece of gold or silver is polished into a ring with the bare hand")
{
    Crafter t(IDR_RINGPART);

    game().recipes.polish = RecipeBook();
    game().recipes.polish.miss = "Nothing to polish.\n";
    game().recipes.polish.rows = {{OTHER, 0, MADE, ""}};
    CHECK_FALSE(t.use());
    CHECK(t.untouched());
    CHECK(t.heard() == "Nothing to polish.\n");
    t.it->temp = OTHER;
    t.it->carried = 0;
    CHECK_FALSE(t.use());
    CHECK(t.heard() == "Too difficult to do on the ground.\n");
    t.it->carried = (unsigned)t.c.nr();
    t.c.hand().hold_money(500);
    CHECK(has(t.use_and_log(), "Polished base"));
    CHECK(t.made()->temp == MADE);
    CHECK(t.it->used == USE_EMPTY);
    CHECK(t.c.hand().money() == 500);
}

TEST_CASE("crafting: a necklace takes a lizard's tooth after the other, until it is full")
{
    Crafter t(IDR_NECKLACE, BASE);

    NecklaceData(t.it).set_maxtemp(BASE + 1);
    t.holds(HERB);
    CHECK_FALSE(t.use());
    CHECK(t.heard() == "Sorry?\n");
    CHECK(t.untouched());
    t.held->temp = IT_LIZARDTOOTH;
    NecklaceData(t.it).set_maxtemp(BASE);
    CHECK_FALSE(t.use());
    CHECK(t.heard() == "It won't fit anymore.\n");
    CHECK(t.untouched());
    NecklaceData(t.it).set_maxtemp(BASE + 1);
    CHECK(t.use());
    CHECK(t.made()->temp == BASE + 1); /* the template after its own */
    CHECK(t.held->used == USE_EMPTY);
}

TEST_CASE("crafting: a part of a key fits one or two others, each making something else")
{
    for (auto [part, result] : {std::pair{HERB, MADE}, {OTHER, BASE}, {MADE, 0}}) {
        INFO("part ", part);
        Crafter t(IDR_LAB8KEY, OTHER + 1);
        Lab8KeyData(t.it).set_fits1(HERB);
        Lab8KeyData(t.it).set_result1(MADE);
        Lab8KeyData(t.it).set_fits2(OTHER);
        Lab8KeyData(t.it).set_result2(BASE);
        t.holds(part);
        CHECK(t.use() == (result != 0));
        CHECK(t.heard() == (result ? "" : "Those don't fit together.\n"));
        if (result) {
            CHECK(t.made()->temp == result);
        } else {
            CHECK(t.untouched());
        }
    }
}

TEST_CASE(
        "crafting: a collector takes each eye once, tells which are missing, and with the last becomes something else")
{
    Crafter t(IDR_EYECOLLECTOR);

    game().sprites.add(300, "items/collector.1");
    game().sprites.add(200, "items/collector.2");
    t.it->sprite[0] = 300;
    copy_text(t.it->description, "A collector.");
    define_item_template(HERB, {.name = "red eye"});
    define_item_template(OTHER, {.name = "blue eye"});
    t.it.set_data(0, HERB);
    t.it.set_data(8, OTHER);
    EyeCollectorData(t.it).set_result(MADE);
    item_kind(IDR_EYECOLLECTOR).look(t.c, t.it);
    CHECK(t.heard() == "A collector.\nThe slot for a red eye is free.\nThe slot for a blue eye is free.\n");

    t.holds(MADE);
    CHECK_FALSE(t.use());
    CHECK(t.heard() == "This doesnt fit.\n");
    CHECK(t.untouched());
    t.held->temp = 0; /* an item of no template is not what an empty slot waits for */
    CHECK_FALSE(t.use());
    t.heard();

    t.holds(OTHER);
    t.it->flags &= ~IF_UPDATE;
    CHECK(has(t.use_and_log(), "Added ingredient to base"));
    CHECK(t.held->used == USE_EMPTY);
    CHECK(t.c.hand().empty());
    CHECK(t.it->used == USE_ACTIVE);
    CHECK(t.it->sprite[0] == 200);
    CHECK(t.it.has(IF_UPDATE));
    CHECK(t.it->temp == 0); /* it is no longer like any other */
    item_kind(IDR_EYECOLLECTOR).look(t.c, t.it);
    CHECK(t.heard() == "A collector.\nThe slot for a red eye is free.\n");
    t.holds(OTHER); /* that slot is taken */
    CHECK_FALSE(t.use());
    t.holds(HERB);
    CHECK(t.use());
    CHECK(t.it->used == USE_EMPTY);
    CHECK(t.c->item[3] == 0);
    CHECK(t.made()->temp == MADE);
    CHECK(t.made().has(IF_UPDATE));
}

/* ---- soulstones ---- */

namespace {

/* a soulstone and what it is used with, with the potions it can make */
struct Stone : Crafter {
    explicit Stone(int held_temp, int held_driver = 0) : Crafter(IDR_SOULSTONE)
    {
        define_item_template(IT_HEALPOTION, {.name = "Healing"});
        define_item_template(IT_MANAPOTION, {.name = "Mana"});
        define_item_template(IT_GREATERHEAL, {.name = "Greater Healing"});
        define_item_template(IT_TORCH, {.name = "Torch"});
        world.item_templates[IT_HEALPOTION].hp[IB_WORN] = 25;
        world.item_templates[IT_MANAPOTION].mana[IB_WORN] = 25;
        world.item_templates[IT_TORCH].max_age[1] = 1000;
        game().tables.soulstone_changes = {{IT_REDFLOWER, IT_HEALPOTION, 10, 0},
                                           {IT_PURPLEFLOWER, IT_MANAPOTION, 0, 10},
                                           {IT_FLASK, IT_MANAPOTION, 0, 0},
                                           {IT_HEALPOTION, IT_GREATERHEAL, 0, 0}};
        holds(held_temp, held_driver);
    }
};

} // namespace

TEST_CASE("a soulstone: a thing becomes what the table says, with the strength it adds; stone and thing are used up")
{
    const struct {
        const char *name;
        int temp, result, hp, mana;
    } rows[] = {{"a red flower", IT_REDFLOWER, IT_HEALPOTION, 35, 0},
                {"a purple flower", IT_PURPLEFLOWER, IT_MANAPOTION, 0, 35},
                {"a flask", IT_FLASK, IT_MANAPOTION, 0, 25},
                {"a healing potion", IT_HEALPOTION, IT_GREATERHEAL, 0, 0}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        Stone t(r.temp);
        CHECK(has(t.use_and_log(), "Added ingredient to base"));
        CHECK(t.it->used == USE_EMPTY);
        CHECK(t.held->used == USE_EMPTY);
        CHECK(t.c.hand().empty());
        CHECK(t.c->item[3] == 0);
        REQUIRE(t.made());
        CHECK(t.made()->temp == r.result);
        CHECK(t.made()->hp[IB_WORN] == r.hp);
        CHECK(t.made()->mana[IB_WORN] == r.mana);
    }
}

TEST_CASE("a soulstone: a torch is as new and burns four times as long")
{
    Stone t(IT_TORCH);

    t.held->damage_state = 3;
    CHECK(t.use());
    CHECK(t.it->used == USE_EMPTY);
    CHECK(t.c.hand().holds(t.held));
    CHECK(t.held->used == USE_ACTIVE);
    CHECK(t.held->damage_state == 0);
    CHECK(t.held->max_age[1] == 4000u);
    CHECK(t.held->carried == (unsigned)t.c.nr());
    CHECK(t.held->temp == 0);
    CHECK(t.held.has(IF_UPDATE));
}

TEST_CASE("a soulstone: two of them become one, with some of the second's experience, up to all of it")
{
    for (int part = 0; part <= 10; part++) { /* each way the die can fall */
        INFO("part ", part);
        Stone t(0, IDR_SOULSTONE);
        const int start = Ranks::start[4] - 5;
        SoulstoneData(t.it).set_exp((unsigned)start);
        SoulstoneData(t.it).set_rank(4);
        SoulstoneData(t.held).set_exp(10);
        for (unsigned seed = 1;; seed++) {
            srandom(seed);
            if (RANDOM(11) == part) {
                srandom(seed);
                break;
            }
        }
        CHECK(t.use());
        const int rank = part >= 5 ? 5 : 4;
        CHECK(SoulstoneData(t.it).exp() == (unsigned)(start + part));
        CHECK(SoulstoneData(t.it).rank() == (unsigned)rank);
        CHECK(std::string(t.it->description) ==
              "Level " + std::to_string(rank) + " soulstone, holding " + std::to_string(start + part) + " exp.");
        CHECK(t.it->used == USE_ACTIVE);
        CHECK(t.held->used == USE_EMPTY);
        CHECK(t.c.hand().empty());
        CHECK(t.heard().empty());
    }

    for (int rank : {20, 21}) {
        Stone t(0, IDR_SOULSTONE);
        SoulstoneData(t.it).set_exp((unsigned)Ranks::start[rank - 1]);
        CHECK(t.use());
        CHECK(t.heard() == (rank > 20 ? "That's as high as they go.\n" : ""));
    }
}

TEST_CASE("a soulstone: with anything that is no equipment nothing happens")
{
    Stone t(HERB);

    game().recipes.soulstone_equipment.clear();
    CHECK_FALSE(t.use());
    CHECK(t.untouched());
    CHECK(t.heard() == "Nothing happened.\n");
    game().recipes.soulstone_equipment.insert(HERB);
    SoulstoneData(t.it).set_rank(1);
    CHECK(t.use());
    CHECK(t.held->used == USE_ACTIVE);
    CHECK(t.held.has(IF_SOULSTONE));
}
