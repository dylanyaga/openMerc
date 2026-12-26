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
 * What a soulstone does to equipment and who pays for it, and crafting with
 * a full item store. How each crafting kind works by itself is in
 * test_crafting_rules.cpp. The last case checks the shipped templates.
 */
#include "testutil.h"

#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/entity.h"
#include "game/items/items.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "game/world/recipes.h"
#include "app/game.h"
#include "core/ranks.h"
#include "app/app.h"

#include "command_speaker.h"

namespace {

/* a player with things of the test's own templates */
struct Crafting {
    BlankWorld w;
    Speaker ann{{.name = "Ann", .attrib = 60, .skill = 40}};
    Character c = ann.c;

    Crafting()
    {
        const struct {
            int temp;
            const char *name;
            int driver;
            unsigned long long flags;
        } things[] = {{IT_SOULSTONE, "Soulstone", IDR_SOULSTONE, IF_TAKE},
                      {IT_BRONZE_SWORD, "Bronze Sword", 0, IF_TAKE | IF_WP_SWORD},
                      {IT_BRONZE_ARMOR, "Bronze Armor", 0, IF_TAKE | IF_ARMOR}};

        for (const auto &t : things) {
            define_item_template(t.temp, {.name = t.name, .flags = t.flags, .driver = t.driver});
        }
        world.item_templates[IT_BRONZE_SWORD].weapon[0] = 10;
        world.item_templates[IT_BRONZE_ARMOR].armor[0] = 10;
        game().recipes.soulstone_equipment = {IT_BRONZE_SWORD, IT_BRONZE_ARMOR};
        game().tables.soulstone_skills = {SK_SWORD, SK_STEALTH, SK_BLESS, SK_CONCEN};
        srandom(11);
    }
    /* an item of template temp in his hand or a slot of his backpack */
    Item hold(int temp)
    {
        Item it = Item::create(temp);

        REQUIRE(it);
        it->carried = (unsigned)c.nr();
        c.hand().hold(it);
        return it;
    }
    Item pack(int temp)
    {
        Item it = Item::create(temp);

        REQUIRE(it);
        it->carried = (unsigned)c.nr();
        c->item[0] = (unsigned)it.nr();
        return it;
    }
    /* a soulstone of this rank (holding `exp`, else a little more than the rank needs) used on a new thing of
       template temp */
    void enhance(int stone_rank, int temp, int exp = 0)
    {
        c.destroy_items();
        stone = pack(IT_SOULSTONE);
        SoulstoneData(stone).set_rank(stone_rank);
        SoulstoneData(stone).set_exp(exp ? exp : Ranks::start[stone_rank - 1] + 100);
        held = hold(temp);
        before = held.rec();
        REQUIRE(item_kind(IDR_SOULSTONE).use(c, stone) == 1);
    }
    void be_of_rank(int rank)
    {
        c->points_tot = rank ? Ranks::start[rank - 1] : 0;
        REQUIRE(c.rank() == rank);
    }
    Item stone, held;
    struct item before; /* the thing before it was enhanced */
};

} // namespace

TEST_CASE("crafting: a soulstone raises only what the table lists, with requirements its user meets now")
{
    Crafting k;
    struct character &c = k.c.rec();
    k.be_of_rank(20); /* the whole rank of a stone goes in */
    /* knows the sword and the dagger, nothing else; no mana */
    for (int n = 0; n < MAXSKILL; n++) {
        c.skill[n][ST_BARE] = 0;
    }
    c.skill[SK_SWORD][ST_BARE] = 30;
    c.skill[SK_DAGGER][ST_BARE] = 12;
    for (int n = 0; n < MAXATTRIB; n++) {
        c.attrib[n][ST_BARE] = 20;
    }
    c.hp[ST_BARE] = 100;
    c.mana[ST_BARE] = 0;

    int armor = 0, sword = 0;
    for (int roll = 0; roll < 60; roll++) {
        k.enhance(20, IT_BRONZE_ARMOR);
        const struct item &before = k.before, &after = k.held.rec();

        INFO("roll ", roll);
        for (int n = 0; n < MAXSKILL; n++) {
            if (!c.skill[n][ST_BARE]) {
                CHECK(int(after.skill[n][IB_REQUIRED]) == int(before.skill[n][IB_REQUIRED]));
                CHECK(int(after.skill[n][IB_WORN]) == int(before.skill[n][IB_WORN]));
            } else {
                CHECK(after.skill[n][IB_REQUIRED] <= std::max<int>(c.skill[n][ST_BARE], before.skill[n][IB_REQUIRED]));
            }
        }
        /* a skill he knows, but none a soulstone raises */
        CHECK(int(after.skill[SK_DAGGER][IB_WORN]) == int(before.skill[SK_DAGGER][IB_WORN]));
        for (int n = 0; n < MAXATTRIB; n++) {
            CHECK(after.attrib[n][IB_REQUIRED] <= std::max<int>(c.attrib[n][ST_BARE], before.attrib[n][IB_REQUIRED]));
        }
        CHECK(after.hp[IB_REQUIRED] <= std::max<int>(c.hp[ST_BARE], before.hp[IB_REQUIRED]));
        CHECK(int(after.mana[IB_REQUIRED]) == int(before.mana[IB_REQUIRED]));
        CHECK(int(after.mana[IB_WORN]) == int(before.mana[IB_WORN]));
        armor += after.armor[0] - before.armor[0];
        sword += after.skill[SK_SWORD][IB_WORN] - before.skill[SK_SWORD][IB_WORN];
    }
    CHECK(armor > 0);
    CHECK(sword > 0);
}

TEST_CASE("crafting: a soulstone whose user has no room left puts all of it into armor")
{
    Crafting k;
    struct character &c = k.c.rec();
    k.be_of_rank(20); /* the whole rank of a stone goes in */
    for (int n = 0; n < MAXSKILL; n++) {
        c.skill[n][ST_BARE] = c.skill[n][ST_BARE] ? 1 : 0;
    }
    for (int n = 0; n < MAXATTRIB; n++) {
        c.attrib[n][ST_BARE] = 1;
    }
    c.hp[ST_BARE] = 1;
    c.mana[ST_BARE] = 1;

    int armor = 0;
    for (int roll = 0; roll < 60; roll++) {
        k.enhance(20, IT_BRONZE_ARMOR);
        const struct item &before = k.before, &after = k.held.rec();
        INFO("roll ", roll);
        CHECK(memcmp(after.attrib, before.attrib, sizeof(before.attrib)) == 0);
        CHECK(memcmp(after.skill, before.skill, sizeof(before.skill)) == 0);
        CHECK(memcmp(after.hp, before.hp, sizeof(before.hp)) == 0);
        CHECK(memcmp(after.mana, before.mana, sizeof(before.mana)) == 0);
        armor += after.armor[0] - before.armor[0];
    }
    /* each stone's 20 rank points end up as armor (half of each roll's strength, rounded
       down); lost strength would leave a fraction of that */
    CHECK(armor >= 60 * 6);
}

TEST_CASE("crafting: a soulstone spends at most its user's rank and keeps the rest")
{
    Crafting k;

    k.be_of_rank(5);
    k.enhance(20, IT_BRONZE_ARMOR);
    CHECK(k.held->min_rank == 5);
    CHECK(k.held->temp == 0); /* no Bronze Armor any more, for a shop or a recipe */
    CHECK(k.held->max_damage == 60000);
    CHECK((k.held->flags & (IF_UPDATE | IF_IDENTIFIED | IF_NOREPAIR | IF_SOULSTONE)) ==
          (IF_UPDATE | IF_IDENTIFIED | IF_NOREPAIR | IF_SOULSTONE));
    CHECK(k.stone.has(IF_UPDATE));
    CHECK(std::string(k.held->description) == "A Bronze Armor enhanced by a rank 5 soulstone.");
    REQUIRE(k.stone.used());
    /* pays what a rank 5 stone holds: a fresh rank 20 stone falls just below rank 20 */
    const int left = Ranks::start[19] + 100 - Ranks::start[4];
    CHECK((int)SoulstoneData(k.stone).exp() == left);
    CHECK(SoulstoneData(k.stone).rank() == 19);
    CHECK(std::string(k.stone->description) == "Level 19 soulstone, holding " + std::to_string(left) + " exp.");
    CHECK(k.c->item[0] == (unsigned)k.stone.nr());
    CHECK(has(all_told(k.ann.ear), "The soulstone enhanced the Bronze Armor and still holds power."));

    /* weaker than its user: all of it goes in, the stone is gone */
    k.enhance(3, IT_BRONZE_ARMOR);
    CHECK(k.held->min_rank == 3);
    CHECK_FALSE(k.stone.used());
    CHECK_FALSE(has(all_told(k.ann.ear), "still holds power"));

    /* a Private spends one rank and can still wear the item */
    k.be_of_rank(0);
    k.enhance(20, IT_BRONZE_ARMOR);
    CHECK(k.held->min_rank == 0);
    REQUIRE(k.stone.used());
    CHECK((int)SoulstoneData(k.stone).exp() == Ranks::start[19] + 100 - Ranks::start[0]);
    CHECK(SoulstoneData(k.stone).rank() == 20);

    /* a stone halfway through rank 20 stays rank 20 for a rank 10 user, not for rank 15 */
    const int mid = (Ranks::start[19] + Ranks::start[20]) / 2;
    for (auto [user, after] : {std::pair{10, 20}, std::pair{15, 19}}) {
        INFO("user rank ", user);
        k.be_of_rank(user);
        k.enhance(20, IT_BRONZE_ARMOR, mid);
        REQUIRE(k.stone.used());
        CHECK((int)SoulstoneData(k.stone).exp() == mid - Ranks::start[user - 1]);
        CHECK((int)SoulstoneData(k.stone).rank() == after);
    }
}

TEST_CASE("crafting: each bonus a soulstone gives comes with the requirement that belongs to it")
{
    Crafting k;
    struct Gained {
        int required, worn;
    };
    const auto gain = [](const auto &after, const auto &before) {
        return Gained{after[IB_REQUIRED] - before[IB_REQUIRED], after[IB_WORN] - before[IB_WORN]};
    };
    int pools[3] = {}, attribs[MAXATTRIB] = {}, skills = 0;

    /* he can use anything but the top */
    k.c->hp[ST_BARE] = k.c->end[ST_BARE] = k.c->mana[ST_BARE] = 900;
    for (auto &a : k.c->attrib) {
        a[ST_BARE] = 100;
    }
    for (auto &s : k.c->skill) {
        s[ST_BARE] = 100;
    }
    k.be_of_rank(20);
    for (int roll = 0; roll < 200; roll++) {
        INFO("roll ", roll);
        k.enhance(20, IT_BRONZE_ARMOR);
        const Gained pool[3] = {gain(k.held->hp, k.before.hp), gain(k.held->end, k.before.end),
                                gain(k.held->mana, k.before.mana)};

        for (int n = 0; n < 3; n++) {
            INFO("pool ", n);
            CHECK(pool[n].required == pool[n].worn * 5); /* 25 and 5 for each point of the stone's strength */
            CHECK(pool[n].worn % 5 == 0);
            pools[n] += pool[n].worn;
        }
        for (int n = 0; n < MAXATTRIB; n++) {
            const Gained a = gain(k.held->attrib[n], k.before.attrib[n]);

            INFO("attribute ", n);
            CHECK(a.required % 3 == 0);
            CHECK(a.worn <= a.required / 3 / 2); /* half the strength, rounded down for each of the rolls */
            CHECK(a.worn >= a.required / 3 / 2 - 5);
            attribs[n] += a.worn;
        }
        for (int s : {SK_SWORD, SK_STEALTH, SK_BLESS, SK_CONCEN}) {
            const Gained a = gain(k.held->skill[s], k.before.skill[s]);

            INFO("skill ", s);
            CHECK(a.required == a.worn * 5);
            skills += a.worn;
        }
        k.held->used = USE_EMPTY;
    }
    for (int gained : pools) {
        CHECK(gained > 0);
    }
    for (int gained : attribs) {
        CHECK(gained > 0);
    }
    CHECK(skills > 0);
}

TEST_CASE("crafting: a soulstone's bonus asks for no more endurance than its user has")
{
    Crafting k;

    k.be_of_rank(20);
    k.c->end[ST_BARE] = 60; /* room for two points of strength */
    int most = 0;

    for (int roll = 0; roll < 200; roll++) {
        k.enhance(20, IT_BRONZE_ARMOR);
        CHECK(k.held->end[IB_REQUIRED] <= 60);
        most = std::max(most, (int)k.held->end[IB_REQUIRED]);
        k.held->used = USE_EMPTY;
    }
    CHECK(most == 50);
}

TEST_CASE("crafting: a soulstone adds armor only to armor and weapon value only to weapons, and may raise endurance")
{
    Crafting k;
    bool weapon_armor = false, armor_weapon = false, weapon = false, armor = false, endurance = false;

    k.be_of_rank(20);
    for (int roll = 0; roll < 200; roll++) {
        k.enhance(20, IT_BRONZE_SWORD);
        weapon |= k.held->weapon[0] > k.before.weapon[0];
        weapon_armor |= k.held->armor[0] != k.before.armor[0];
        k.enhance(20, IT_BRONZE_ARMOR);
        armor |= k.held->armor[0] > k.before.armor[0];
        armor_weapon |= k.held->weapon[0] != k.before.weapon[0];
        endurance |= k.held->end[IB_WORN] != k.before.end[IB_WORN];
    }
    CHECK(weapon);
    CHECK(armor);
    CHECK_FALSE(weapon_armor);
    CHECK_FALSE(armor_weapon);
    CHECK(endurance);
}

TEST_CASE("crafting: with the item store full the parts make room for the result")
{
    constexpr int FLASK = 900, HERB = 901, POTION = 902, NECKLACE = 910, GOLD = 920, RING = 921;
    const struct {
        int driver, base, held, made;
    } rows[] = {{IDR_POTION, FLASK, HERB, POTION},
                {IDR_NECKLACE, NECKLACE, IT_LIZARDTOOTH, NECKLACE + 1},
                {IDR_RINGPART, GOLD, 0, RING}};

    for (const auto &r : rows) {
        INFO("template ", r.base);
        Crafting k;

        for (int temp : {r.held, r.made}) {
            define_item_template(temp ? temp : 999, {.name = "part"});
        }
        define_item_template(r.base, {.name = "base", .driver = r.driver});
        world.item_templates[NECKLACE].data[IDD_NECKLACE_MAXTEMP] = NECKLACE + 1;
        game().recipes.potion.rows = {{FLASK, HERB, POTION, ""}};
        game().recipes.polish.rows = {{GOLD, 0, RING, ""}};
        Item it = k.pack(r.base);
        if (r.held) {
            k.hold(r.held);
        }
        for (int n = 1; n < MAXITEM; n++) {
            if (world.items[n].used == USE_EMPTY) {
                world.items[n].used = USE_ACTIVE;
            }
        }
        const struct item zero = world.items[0];

        CHECK(item_kind(r.driver).use(k.c, it) == 1);
        CHECK(memcmp(&world.items[0], &zero, sizeof(zero)) == 0);
        int got = 0;
        for (auto [slot, made] : k.c.inventory()) {
            got = made->temp;
        }
        CHECK(got == r.made);
    }
}

TEST_SUITE_BEGIN("content");

TEST_CASE("crafting: what the templates say goes together and comes of it exists")
{
    OpenWorld w;
    auto exists = [](unsigned temp) {
        return temp < (unsigned)MAXTITEM && world.item_templates[temp].used;
    };
    int kinds = 0;

    for (int t = 1; t < MAXTITEM; t++) {
        const struct item &r = world.item_templates[t];
        if (!r.used) {
            continue;
        }
        INFO("template ", t, " ", r.name);
        if (r.driver == IDR_LAB8KEY) {
            kinds++;
            for (int n = 0; n < 4; n += 2) { /* a part it fits, and what they make */
                CHECK((r.data[n] == 0) == (r.data[n + 1] == 0));
                const bool both = !r.data[n] || (exists(r.data[n]) && exists(r.data[n + 1]));
                CHECK(both);
            }
        } else if (r.driver == IDR_EYECOLLECTOR) {
            kinds++;
            int eyes = 0;
            for (int n = 0; n < 9; n++) {
                eyes += r.data[n] != 0;
                const bool known = !r.data[n] || exists(r.data[n]);
                CHECK(known);
            }
            CHECK(eyes > 0);
            CHECK(exists(r.data[IDD_EYES_RESULT]));
        } else if (r.driver == IDR_NECKLACE) {
            kinds++;
            for (unsigned n = (unsigned)t; n <= r.data[IDD_NECKLACE_MAXTEMP];
                 n++) { /* one more tooth is the next template */
                CHECK(exists(n));
            }
        }
    }
    CHECK(kinds > 0);
    for (int t : {IT_HEALPOTION, IT_MANAPOTION, IT_GREATERHEAL, IT_GREATERMANA, IT_LIZARDTOOTH}) {
        INFO("template ", t);
        CHECK(exists((unsigned)t));
    }
}

TEST_SUITE_END();
