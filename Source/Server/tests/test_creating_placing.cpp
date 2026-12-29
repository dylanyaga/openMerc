/**************************************************************************

This file is part of 'Mercenaries of Astonia v2'
Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
All rights reserved.

openMerc, the 2026 modernization: Dylan Yaga.
If you use this version, please credit both: "based on the Mercenaries
of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * Making things and putting them places (game/characters/creation.cpp,
 * game/world/placement.cpp): items and characters from templates, NPCs with
 * what they carry, and dropping, placing, taking and releasing. Each case
 * writes the templates it makes from.
 */
#include "testutil.h"

#include <string.h>

#include <set>
#include <string>

#include "core/server.h"
#include "Common/spell_visuals.h"
#include "app/game.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/brains/npc_brain.h"
#include "core/npc_special.h"

#include "fixture.h"

namespace {

constexpr int TEMPLATE = 5; /* a character template number the cases write */

bool is_used(const struct item &it)
{
    return it.used != USE_EMPTY;
}

int items_in_use()
{
    int n = 0;

    for (int in = 1; in < MAXITEM; in++) {
        n += is_used(world.items[in]);
    }
    return n;
}

} // namespace

TEST_CASE("creating items: an item is a copy of its template, with the template's number")
{
    BlankWorld w;

    define_item_template(IT_REDFLOWER, {.name = "flower", .value = 5, .sprite = 99});
    Item a = Item::create(IT_REDFLOWER), b = Item::create(IT_REDFLOWER);

    REQUIRE(a);
    REQUIRE(b);
    CHECK(a.nr() != b.nr());
    CHECK(a->temp == IT_REDFLOWER);
    CHECK(std::string(a->name) == "flower");
    CHECK(a->value == 5);
    CHECK(a->sprite[0] == 99);
    CHECK(a->used == USE_ACTIVE);
}

TEST_CASE("creating items: no item is made from a number that is no template, and an unused one is logged")
{
    BlankWorld w;

    CHECK_FALSE(Item::create(0));
    CHECK_FALSE(Item::create(-3));
    CHECK_FALSE(Item::create(MAXTITEM));
    const std::string said = logged([] { CHECK_FALSE(Item::create(IT_REDFLOWER)); });

    CHECK(said.find("unused template") != std::string::npos);
    CHECK(items_in_use() == 0);
}

TEST_CASE("creating items: with no free item number none is made, and the log says the items ran out")
{
    BlankWorld w;

    define_item_template(IT_REDFLOWER, {.name = "flower"});
    for (int in = 1; in < MAXITEM; in++) {
        world.items[in].used = USE_ACTIVE;
    }
    game().item_pool.init();
    const std::string said = logged([] { CHECK_FALSE(Item::create(IT_REDFLOWER)); });

    CHECK(said.find("MAXITEM reached") != std::string::npos);
}

TEST_CASE("creating items: a unique item exists once, and is made again when the first is gone")
{
    BlankWorld w;

    define_item_template(IT_REDFLOWER, {.name = "relic", .flags = IF_TAKE | IF_UNIQUE});
    Item first = Item::create(IT_REDFLOWER);

    REQUIRE(first);
    CHECK_FALSE(Item::create(IT_REDFLOWER));
    first->used = USE_EMPTY;
    CHECK(Item::create(IT_REDFLOWER));
}

TEST_CASE("creating characters: a copy of the template with its own name, passwords and description")
{
    BlankWorld w;

    define_char_template(TEMPLATE, {.name = "Template", .kindred = KIN_TEMPLAR | KIN_FEMALE, .hp = 120});
    Character a = Character::create(TEMPLATE, 0), b = Character::create(TEMPLATE, 0);

    REQUIRE(a);
    REQUIRE(b);
    CHECK(a.nr() != b.nr());
    CHECK(a->temp == TEMPLATE);
    CHECK(a->hp[ST_BARE] == 120);
    CHECK(std::string(a->name) != std::string(b->name)); /* every name is made up and none is used twice */
    CHECK(std::string(a->reference) == std::string(a->name));
    CHECK(a->pass1 != 0);
    CHECK(std::string(a->description).find("Templar") != std::string::npos);
    CHECK(std::string(a->description).find("She") != std::string::npos);
    CHECK(a->a_hp == 1000000);
    CHECK(a->a_end == 1000000);
    CHECK(a->a_mana == 1000000);
}

TEST_CASE("creating characters: the description says what the character is, by race and sex")
{
    struct NameKind {
        unsigned kindred;
        const char *race, *pronoun;
    };
    static const NameKind kinds[] = {{KIN_TEMPLAR | KIN_MALE, "Templar", "He"},
                                     {KIN_HARAKIM | KIN_FEMALE, "Harakim", "She"},
                                     {KIN_MERCENARY | KIN_MALE, "Mercenary", "He"},
                                     {KIN_SEYAN_DU | KIN_FEMALE, "Seyan'Du", "She"},
                                     {KIN_MONSTER, "Monster", "It"},
                                     {KIN_MONSTER | KIN_MALE, "Monster", "He"},
                                     {KIN_MONSTER | KIN_FEMALE, "Monster", "She"},
                                     {0, "Monster", "It"}}; /* a ghost companion */

    for (const NameKind &k : kinds) {
        BlankWorld w;

        define_char_template(TEMPLATE, {.kindred = k.kindred});
        Character c = Character::create(TEMPLATE, 0);
        const std::string d = c->description;

        INFO(k.race);
        REQUIRE(c);
        CHECK(d.find(std::string("is a ") + k.race) != std::string::npos);
        CHECK(d.find(std::string(". ") + k.pronoun + " looks somewhat nondescript.") != std::string::npos);
    }
}

TEST_CASE("creating characters: with their items they carry new ones made from the template's numbers, without none")
{
    BlankWorld w;

    define_item_template(IT_REDFLOWER, {.name = "flower"});
    define_char_template(TEMPLATE, {});
    world.char_templates[TEMPLATE].item[3] = IT_REDFLOWER;
    world.char_templates[TEMPLATE].worn[WN_RHAND] = IT_REDFLOWER;
    world.char_templates[TEMPLATE].citem = IT_REDFLOWER;
    world.char_templates[TEMPLATE].spell[0] = 77; /* a template's spell slot is not carried over */

    Character with = Character::create(TEMPLATE, 1);
    REQUIRE(with);
    CHECK(with->item[3] != 0);
    CHECK(Item(with->item[3])->carried == (unsigned)with.nr());
    CHECK(Item(with->item[3])->temp == IT_REDFLOWER);
    CHECK(with->worn[WN_RHAND] != 0);
    CHECK(Item(with->worn[WN_RHAND])->carried == (unsigned)with.nr());
    CHECK(with->citem != 0);
    CHECK(Item(with->citem)->carried == (unsigned)with.nr());
    CHECK(with->spell[0] == 0);

    Character without = Character::create(TEMPLATE, 0);
    REQUIRE(without);
    CHECK(without->item[3] == 0);
    CHECK(without->worn[WN_RHAND] == 0);
    CHECK(without->citem == 0);
}

TEST_CASE("creating characters: when an item cannot be made nobody is, and what was made goes again")
{
    BlankWorld w;

    define_item_template(IT_REDFLOWER, {.name = "flower"});
    define_item_template(IT_BLANK, {.name = "relic", .flags = IF_TAKE | IF_UNIQUE});
    Item taken = Item::create(IT_BLANK); /* the unique one exists already */
    REQUIRE(taken);
    define_char_template(TEMPLATE, {});
    world.char_templates[TEMPLATE].item[0] = IT_REDFLOWER;
    world.char_templates[TEMPLATE].item[1] = IT_BLANK;
    const int before = items_in_use();

    CHECK_FALSE(Character::create(TEMPLATE, 1));
    CHECK(items_in_use() == before);
    for (int cn = 1; cn < MAXCHARS; cn++) {
        CHECK(world.chars[cn].used == USE_EMPTY);
    }
}

TEST_CASE("creating characters: a worn or held item that cannot be made stops it as well")
{
    for (int where = 0; where < 2; where++) {
        BlankWorld w;

        define_item_template(IT_BLANK, {.name = "relic", .flags = IF_TAKE | IF_UNIQUE});
        REQUIRE(Item::create(IT_BLANK)); /* the unique one exists already */
        define_char_template(TEMPLATE, {});
        if (where == 0) {
            world.char_templates[TEMPLATE].worn[WN_RHAND] = IT_BLANK;
        } else {
            world.char_templates[TEMPLATE].citem = IT_BLANK;
        }
        INFO("worn (0) or held (1): ", where);
        CHECK_FALSE(Character::create(TEMPLATE, 1));
    }
}

TEST_CASE("creating characters: with every slot of the table used none is made, and the log says so")
{
    BlankWorld w;

    define_char_template(TEMPLATE, {});
    for (int cn = 1; cn < MAXCHARS; cn++) {
        world.chars[cn].used = USE_ACTIVE;
    }
    const std::string said = logged([] { CHECK_FALSE(Character::create(TEMPLATE, 0)); });

    CHECK(said.find("MAXCHARS reached") != std::string::npos);
}

TEST_CASE("destroying a character's items: everything it carries, wears, casts and holds; a player's depot too")
{
    for (bool player : {false, true}) {
        BlankWorld w;
        Character c = player ? make_player({.name = "P"}) : make_npc({.name = "N"});
        std::vector<Item> all;

        auto fill = [&](unsigned *slot) {
            Item it = make_item({.name = "x", .x = ARENA_X + 6, .y = ARENA_Y + (player ? 1 : 2) + (int)all.size()});
            world.map[it->x + it->y * MAPX].it = 0;
            *slot = (unsigned)it.nr();
            all.push_back(it);
        };
        fill(&c->item[0]);
        fill(&c->item[39]);
        fill(&c->worn[WN_LHAND]);
        fill(&c->spell[1]);
        fill(&c->depot[2]);
        Item held = make_item({.name = "held", .x = ARENA_X + 9, .y = ARENA_Y + (player ? 1 : 2)});
        world.map[held->x + held->y * MAPX].it = 0;
        c->citem = (unsigned)held.nr();

        c->flags &= ~CF_UPDATE;
        c.destroy_items();
        CHECK(c.has(CF_UPDATE));
        CHECK(c->item[0] == 0);
        CHECK(c->item[39] == 0);
        CHECK(c->worn[WN_LHAND] == 0);
        CHECK(c->spell[1] == 0);
        CHECK(c->citem == 0);
        CHECK(all[0]->used == USE_EMPTY);
        CHECK(all[1]->used == USE_EMPTY);
        CHECK(all[2]->used == USE_EMPTY);
        CHECK(all[3]->used == USE_EMPTY);
        CHECK(held->used == USE_EMPTY);
        CHECK((all[4]->used == USE_EMPTY) == player); /* only a player has a depot */
        CHECK((c->depot[2] == 0) == player);
    }
}

TEST_CASE("creating items for a character: an evil one's weapon is sometimes a unique version, nobody else's ever")
{
    BlankWorld w;
    const int plain = IT_STEEL_SWORD;
    const int uniques[] = {IT_GORN_STEEL_SWORD, IT_KWAI_STEEL_SWORD, IT_PURPLE_STEEL_SWORD, IT_SKUA_STEEL_SWORD};

    game().tables.rare_weapons = {{plain, {uniques[0], uniques[1], uniques[2], uniques[3]}}};
    define_item_template(plain, {.name = "sword"});
    world.item_templates[plain].max_damage = 100;
    for (int u : uniques) {
        define_item_template(u, {.name = "unique sword"});
    }
    Character evil = make_npc({.name = "Evil", .alignment = -50}),
              good = make_npc({.name = "Good", .alignment = 0, .x = ARENA_X + 3});
    std::set<int> got;
    int plain_count = 0, worn_once = 0, most_damage = 0;

    srandom(5);
    for (int n = 0; n < 4000; n++) {
        Item it = Item::create_for(plain, evil);

        got.insert(it->temp);
        plain_count += it->temp == plain;
        if (it->temp == plain) {
            CHECK(it->current_damage < it->max_damage); /* a worn weapon of a random condition */
            CHECK(it->damage_state <= 1);
            most_damage = max(most_damage, (int)it->current_damage);
            worn_once += it->damage_state == 1;
        }
    }
    for (int u : uniques) {
        INFO("unique ", u);
        CHECK(got.count(u) == 1); /* each set gets its own roll, one in 150 */
    }
    CHECK(plain_count > 3800);
    CHECK(worn_once > plain_count / 3); /* half of them are worn one step already */
    CHECK(worn_once < plain_count * 2 / 3);
    CHECK(most_damage > 90); /* of a hundred */
    for (int n = 0; n < 1000; n++) {
        CHECK(Item::create_for(plain, good)->temp == plain);
    }
}

TEST_CASE("spawning NPCs: they carry new items made from the template, with their mana and wits about them")
{
    BlankWorld w;

    define_item_template(IT_REDFLOWER, {.name = "flower"});
    define_char_template(TEMPLATE, {.name = "Rat", .x = ARENA_X, .y = ARENA_Y});
    world.char_templates[TEMPLATE].item[2] = IT_REDFLOWER;
    world.char_templates[TEMPLATE].worn[WN_RHAND] = IT_REDFLOWER;
    world.char_templates[TEMPLATE].citem = IT_REDFLOWER;
    world.char_templates[TEMPLATE].spell[0] = 77;
    world.char_templates[TEMPLATE].x = ARENA_X;
    world.char_templates[TEMPLATE].y = ARENA_Y;

    Npc rat = Npc::spawn(TEMPLATE, 1);
    REQUIRE(rat);
    CHECK(rat->temp == TEMPLATE);
    CHECK(Item(rat->item[2])->carried == (unsigned)rat.nr());
    CHECK(Item(rat->worn[WN_RHAND])->carried == (unsigned)rat.nr());
    CHECK(Item(rat->citem)->carried == (unsigned)rat.nr());
    CHECK(rat->spell[0] == 0);
    CHECK(rat->a_hp == 1000000);
    CHECK(rat->a_end == 1000000);
    CHECK(rat->dir == DX_DOWN);
    CHECK(rat->any.awake == minutes(1));
    CHECK(world.map[ARENA_X + ARENA_Y * MAPX].ch == (unsigned)rat.nr()); /* dropped where the template says */
}

TEST_CASE("spawning NPCs: a meditating one has full mana, the others a random amount that is mostly small")
{
    BlankWorld w;
    int most = 0, total = 0;

    define_char_template(TEMPLATE, {.name = "Mage", .mana = 50});
    world.char_templates[TEMPLATE].skill[SK_MEDIT][ST_BARE] = 10;
    Npc mage = Npc::spawn(TEMPLATE, 0);
    REQUIRE(mage);
    CHECK(mage->a_mana == 1000000);

    define_char_template(TEMPLATE, {.name = "Rat"});
    srandom(3);
    for (int n = 0; n < 500; n++) {
        Npc rat = Npc::spawn(TEMPLATE, 0);

        REQUIRE(rat);
        CHECK(rat->a_mana >= 0);
        CHECK(rat->a_mana <= 7 * 7 * 7 * 7 * 100);
        CHECK(rat->a_mana % 100 == 0);
        total++;
        most += rat->a_mana < 15 * 100;
        rat.destroy_items();
        rat->used = USE_EMPTY;
    }
    CHECK(most > 0); /* the product of four small random numbers: often small, sometimes large */
    CHECK(most < total);
}

TEST_CASE("spawning NPCs: an evil one that has items sometimes finds a bonus item in a free slot")
{
    BlankWorld w;

    define_item_template(18, {.name = "start"});
    define_item_template(19, {.name = "bonus"});
    game().tables.treasures = {{-1, {19}, {19}}};
    define_char_template(TEMPLATE, {.name = "Thug", .alignment = -50});
    world.char_templates[TEMPLATE].item[0] = 18;
    int bonus = 0;

    srandom(11);
    for (int n = 0; n < 1500; n++) {
        Npc thug = Npc::spawn(TEMPLATE, 0);

        REQUIRE(thug);
        bonus += thug->item[1] != 0;
        CHECK(holds_well(thug));
        thug.destroy_items();
        thug->used = USE_EMPTY;
    }
    CHECK(bonus > 20); /* one in 25 at the most */
    CHECK(bonus < 400);

    /* a good one, or one with nothing to start with, never */
    define_char_template(TEMPLATE, {.name = "Saint", .alignment = 50});
    world.char_templates[TEMPLATE].item[0] = 18;
    for (int n = 0; n < 300; n++) {
        Npc saint = Npc::spawn(TEMPLATE, 0);

        REQUIRE(saint);
        CHECK(saint->item[1] == 0);
        saint.destroy_items();
        saint->used = USE_EMPTY;
    }
}

TEST_CASE("spawning NPCs: with no free spot nobody is spawned, and with no free character or item, neither")
{
    BlankWorld w;

    define_item_template(IT_REDFLOWER, {.name = "flower"});
    define_char_template(TEMPLATE, {.name = "Rat"});
    world.char_templates[TEMPLATE].item[0] = IT_REDFLOWER;
    world.char_templates[TEMPLATE].x = ARENA_X;
    world.char_templates[TEMPLATE].y = ARENA_Y;
    world.map[ARENA_X + ARENA_Y * MAPX].flags |= MF_MOVEBLOCK;
    const int items_before = items_in_use();

    CHECK_FALSE(Npc::spawn(TEMPLATE, 1)); /* the tile is blocked: it goes again with its items */
    CHECK(items_in_use() == items_before);
    CHECK(Npc::spawn(TEMPLATE, 0)); /* dropping nowhere is fine */

    define_item_template(IT_BLANK, {.name = "relic", .flags = IF_TAKE | IF_UNIQUE});
    REQUIRE(Item::create(IT_BLANK));
    world.char_templates[TEMPLATE].item[1] = IT_BLANK;
    CHECK_FALSE(Npc::spawn(TEMPLATE, 0)); /* an item that cannot be made */
    world.char_templates[TEMPLATE].item[1] = 0;
    world.char_templates[TEMPLATE].worn[WN_RHAND] = IT_BLANK;
    CHECK_FALSE(Npc::spawn(TEMPLATE, 0)); /* nor a worn one */

    for (int cn = 1; cn < MAXCHARS; cn++) {
        world.chars[cn].used = USE_ACTIVE;
    }
    world.char_templates[TEMPLATE].item[1] = 0;
    const std::string said = logged([] { CHECK_FALSE(Npc::spawn(TEMPLATE, 0)); });
    CHECK(said.find("MAXCHARS reached") != std::string::npos);
}

TEST_CASE("dropping items: onto a free tile, with the position and light it gives; not onto a blocked one")
{
    BlankWorld w;
    const int x = ARENA_X + 5, y = ARENA_Y + 5, m = x + y * MAPX;
    Item lamp = make_item({.name = "lamp", .x = ARENA_X, .y = ARENA_Y + 20});

    lamp->light[0] = 20;
    lamp->light[1] = 60;
    world.map[lamp->x + lamp->y * MAPX].it = 0;

    CHECK_FALSE(lamp.drop_at(-1, 5));
    CHECK_FALSE(lamp.drop_at(MAPX, 5));
    for (unsigned long long block : {MF_MOVEBLOCK, MF_DEATHTRAP}) {
        world.map[m].flags = block;
        CHECK_FALSE(lamp.drop_at(x, y));
        world.map[m].flags = 0;
    }
    world.map[m].fsprite = 5;
    CHECK_FALSE(lamp.drop_at(x, y));
    world.map[m].fsprite = 0;
    world.map[m].to_ch = 3;
    CHECK_FALSE(lamp.drop_at(x, y));
    world.map[m].to_ch = 0;
    world.map[m].ch = 3;
    CHECK_FALSE(lamp.drop_at(x, y));
    world.map[m].ch = 0;
    world.map[m].it = 99;
    CHECK_FALSE(lamp.drop_at(x, y));
    world.map[m].it = 0;

    const int before = world.map[m].light;

    REQUIRE(lamp.drop_at(x, y));
    CHECK(world.map[m].it == (unsigned)lamp.nr());
    CHECK(lamp->x == x);
    CHECK(lamp->y == y);
    CHECK(lamp->carried == 0u);
    CHECK(world.map[m].light > before); /* the light of an item that is off */

    Item lit = make_item({.name = "torch", .x = ARENA_X, .y = ARENA_Y + 21});
    lit->light[0] = 0;
    lit->light[1] = 60;
    lit->active = 100;
    world.map[lit->x + lit->y * MAPX].it = 0;
    const int brighter = world.map[m + 10].light;
    REQUIRE(lit.drop_at(x + 10, y));
    CHECK(world.map[m + 10].light > brighter); /* an item that is on gives its other light */
}

TEST_CASE("dropping items near a tile: the tile itself, else the first free one around it that can be walked to")
{
    BlankWorld w;
    const int x = ARENA_X + 5, y = ARENA_Y + 5;
    make_item({.name = "a", .x = x, .y = y});
    Item b = make_item({.name = "b", .x = ARENA_X, .y = ARENA_Y});

    world.map[b->x + b->y * MAPX].it = 0;
    REQUIRE(b.drop_near(x, y)); /* the tile is taken: the next in order, one to the right */
    CHECK(b->x == x + 1);
    CHECK(b->y == y);
    Item c = make_item({.name = "c", .x = ARENA_X, .y = ARENA_Y + 1});

    world.map[c->x + c->y * MAPX].it = 0;
    REQUIRE(c.drop_near(x, y));
    CHECK(c->x == x - 1);
    CHECK(c->y == y);

    /* surrounded by blocked ground there is no place */
    Item d = make_item({.name = "d", .x = ARENA_X, .y = ARENA_Y + 2});
    world.map[d->x + d->y * MAPX].it = 0;
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            if (dx || dy) {
                world.map[(x + dx) + (y + dy) * MAPX].flags |= MF_MOVEBLOCK;
            }
        }
    }
    CHECK_FALSE(d.drop_near(x, y));
}

TEST_CASE("placing characters: onto a free tile of the map's inside, not onto what blocks or is taken")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat", .x = ARENA_X, .y = ARENA_Y});
    const int x = ARENA_X + 4, y = ARENA_Y + 4, m = x + y * MAPX;

    for (auto [px, py] : {std::pair{0, 5}, std::pair{MAPX - 1, 5}, std::pair{5, 0}, std::pair{5, MAPY - 1}}) {
        CHECK_FALSE(c.place_at(px, py)); /* the outermost ring is not for characters */
    }
    CHECK(c.place_at(1, 1));
    CHECK(c.place_at(MAPX - 2, MAPY - 2));
    for (unsigned long long block : {MF_MOVEBLOCK, MF_TAVERN, MF_DEATHTRAP}) {
        world.map[m].flags = block;
        CHECK_FALSE(c.place_at(x, y));
        world.map[m].flags = 0;
    }
    world.map[m].ch = 7;
    CHECK_FALSE(c.place_at(x, y));
    world.map[m].ch = 0;
    world.map[m].to_ch = 7;
    CHECK_FALSE(c.place_at(x, y));
    world.map[m].to_ch = 0;
    make_item({.name = "wall", .flags = IF_MOVEBLOCK, .x = x, .y = y});
    CHECK_FALSE(c.place_at(x, y));
    world.map[m].it = 0;
    make_item({.name = "stone", .x = x, .y = y}); /* an item that does not block does not matter */
    REQUIRE(c.place_at(x, y));
    CHECK(c->x == x);
    CHECK(c->y == y);
    CHECK(c->tox == x);
    CHECK(c->toy == y);
    CHECK(world.map[m].ch == (unsigned)c.nr());
}

TEST_CASE("placing characters near a tile: the tile, else the first free one around it, seen from where it is")
{
    BlankWorld w;
    make_npc({.name = "A", .x = ARENA_X, .y = ARENA_Y});
    Character b = make_npc({.name = "B", .x = ARENA_X + 10, .y = ARENA_Y});

    world.map[ARENA_X + ARENA_Y * MAPX].ch = 0; /* b is put by hand where a stood: lift a */
    REQUIRE(b.place_near(ARENA_X, ARENA_Y));
    CHECK(b->x == ARENA_X);
    CHECK(b->y == ARENA_Y);
    Character c = make_npc({.name = "C", .x = ARENA_X + 20, .y = ARENA_Y + 20});

    REQUIRE(c.place_near(ARENA_X, ARENA_Y)); /* taken: the next to the right */
    CHECK(c->x == ARENA_X + 1);
    CHECK(c->y == ARENA_Y);
    Character d = make_npc({.name = "D", .x = ARENA_X + 20, .y = ARENA_Y + 21});

    REQUIRE(d.place_near(ARENA_X, ARENA_Y, ARENA_X, ARENA_Y)); /* the same, as reached from the tile itself */
    CHECK(d->x == ARENA_X - 1);
}

TEST_CASE("transferring characters: to the tile or beside it, else three tiles away, and back where it was if none")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat", .x = ARENA_X, .y = ARENA_Y});

    c->status = 5;
    c->attack_cn = 9;
    c.walk_to(77, ARENA_Y);
    REQUIRE(c.transfer_to(ARENA_X + 30, ARENA_Y));
    CHECK(c->x == ARENA_X + 30);
    CHECK(c->status == 0);
    CHECK(c->attack_cn == 0);
    CHECK_FALSE(c.is_walking());
    CHECK(world.map[ARENA_X + ARENA_Y * MAPX].ch == 0u);
    CHECK(world.map[(ARENA_X + 30) + ARENA_Y * MAPX].ch == (unsigned)c.nr());

    /* the spot and its neighbours all taken: it lands three tiles to the right, else left, below, above */
    const int bx = ARENA_X - 30, by = ARENA_Y;
    auto take_around = [](int cx, int cy) {
        for (int dy = -2; dy <= 2; dy++) {
            for (int dx = -2; dx <= 2; dx++) {
                world.map[(cx + dx) + (cy + dy) * MAPX].ch = MAXCHARS - 1; /* nobody, but the tile is taken */
            }
        }
    };
    const int tries[][2] = {{3, 0}, {-3, 0}, {0, 3}, {0, -3}};
    take_around(bx, by);
    for (const auto &t : tries) {
        REQUIRE(c.transfer_to(bx, by));
        INFO("landing ", t[0], ",", t[1]);
        CHECK(c->x == bx + t[0]);
        CHECK(c->y == by + t[1]);
        take_around(bx + t[0], by + t[1]); /* where it stood is taken too: it is moved off by hand */
        c->x = c->tox = ARENA_X;
        c->y = c->toy = ARENA_Y;
        world.map[ARENA_X + ARENA_Y * MAPX].ch = (unsigned)c.nr();
    }

    /* nothing is free anywhere near: it stays where it was */
    const int tx = ARENA_X, ty = ARENA_Y + 60;
    for (int dy = -8; dy <= 8; dy++) {
        for (int dx = -8; dx <= 8; dx++) {
            world.map[(tx + dx) + (ty + dy) * MAPX].ch = MAXCHARS - 1; /* nobody, but the tile is taken */
        }
    }
    const int ox = c->x, oy = c->y;
    CHECK_FALSE(c.transfer_to(tx, ty));
    CHECK(c->x == ox);
    CHECK(c->y == oy);
    CHECK(world.map[ox + oy * MAPX].ch == (unsigned)c.nr());
}

TEST_CASE("giving items to characters: into the first free slot, not to the dead or into a full inventory")
{
    BlankWorld w;
    Character c = make_player({.name = "P"});
    Item a = make_item({.name = "a", .x = ARENA_X + 5, .y = ARENA_Y}),
         b = make_item({.name = "b", .x = ARENA_X + 6, .y = ARENA_Y});

    world.map[a->x + a->y * MAPX].it = 0;
    world.map[b->x + b->y * MAPX].it = 0;
    CHECK_FALSE(c.take(Item(0)));
    REQUIRE(c.take(a));
    CHECK(c->item[0] == (unsigned)a.nr());
    CHECK(a->carried == (unsigned)c.nr());
    CHECK(a->x == 0);
    CHECK(a->y == 0);
    REQUIRE(c.take(b));
    CHECK(c->item[1] == (unsigned)b.nr());
    c->item[0] = 0;
    Item d = make_item({.name = "d", .x = ARENA_X + 7, .y = ARENA_Y});
    REQUIRE(c.take(d));
    CHECK(c->item[0] == (unsigned)d.nr()); /* the first free slot, not the next */

    Item e = make_item({.name = "e", .x = ARENA_X + 8, .y = ARENA_Y});
    for (int n = 0; n < MAXINV; n++) {
        c->item[n] = 5;
    }
    CHECK_FALSE(c.take(e));
    c->used = USE_EMPTY;
    c->item[0] = 0;
    CHECK_FALSE(c.take(e)); /* nobody to take it */
}

TEST_CASE("receiving an item: into the pack, else the hand, else beside him; with no room anywhere it is gone")
{
    BlankWorld w;
    Listener ear(MAXPLAYER - 1);
    Character c = make_player({.name = "P"});
    const auto thing = [] {
        return make_item({.name = "thing", .x = ARENA_X + 20, .y = ARENA_Y});
    };
    const auto lifted = [&thing] {
        Item it = thing();

        Tile::at(it->x, it->y)->it = 0;
        return it;
    };

    ear.attach(c.nr());
    const Item first = lifted();
    CHECK(c.receive(first));
    CHECK(c->item[0] == (unsigned)first.nr());
    for (int slot = 1; slot < MAXINV; slot++) {
        carry_item(c, Carried::pack, slot);
    }

    const Item second = lifted();
    c->flags &= ~CF_UPDATE;
    CHECK(c.receive(second));
    CHECK(c.hand().holds(second));
    CHECK(holds_well(c));
    CHECK(c.has(CF_UPDATE));
    CHECK(all_told(ear).empty());

    const Item third = lifted();
    CHECK(c.receive(third));
    CHECK(c.hand().holds(second));
    CHECK(third->carried == 0u);
    CHECK(Tile::at(third->x, third->y)->it == (unsigned)third.nr());
    CHECK(abs(third->x - c->x) <= 3);
    CHECK(has(all_told(ear), "Your backpack is full: the thing lies beside you."));

    const Item fourth = lifted();
    for (int y = c->y - 10; y <= c->y + 10; y++) {
        for (int x = c->x - 10; x <= c->x + 10; x++) {
            Tile::at(x, y)->flags |= MF_MOVEBLOCK;
        }
    }
    CHECK_FALSE(c.receive(fourth));
    CHECK(fourth->used == USE_EMPTY);
}

TEST_CASE("taking items from characters: from the hand, the backpack or the worn ones, or not at all")
{
    BlankWorld w;
    Character c = make_player({.name = "P"});
    Item hand = make_item({.name = "h", .carrier = c}), pack = make_item({.name = "p", .carrier = c}),
         worn = make_item({.name = "w", .carrier = c}),
         other = make_item({.name = "o", .x = ARENA_X + 5, .y = ARENA_Y});

    c->item[0] = c->item[1] = c->item[2] = 0;
    c->citem = (unsigned)hand.nr();
    c->item[4] = (unsigned)pack.nr();
    c->worn[WN_NECK] = (unsigned)worn.nr();
    for (Item it : {hand, pack, worn}) {
        it->carried = (unsigned)c.nr();
    }

    c->flags &= ~CF_UPDATE;
    REQUIRE(c.release(hand));
    CHECK(c.has(CF_UPDATE));
    CHECK(c->citem == 0);
    REQUIRE(c.release(pack));
    CHECK(c->item[4] == 0);
    REQUIRE(c.release(worn));
    CHECK(c->worn[WN_NECK] == 0);
    CHECK(worn->carried == 0u);
    CHECK_FALSE(c.release(other)); /* not theirs */
}

TEST_CASE("city guards shout when a monster comes in sight, at most every three minutes, and tell the players")
{
    BlankWorld w;
    Character guard = make_npc({.name = "Guard", .special = NSP_NONE, .x = ARENA_X, .y = ARENA_Y});
    Character monster = make_npc({.name = "Monster", .x = ARENA_X + 3, .y = ARENA_Y});
    Character player = make_player({.name = "P", .x = ARENA_X + 6, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);
    ear.attach(player.nr());
    const NpcSight *city = npc_sight(NSS_CITYGUARD), *outpost = npc_sight(NSS_OUTPOSTGUARD);

    REQUIRE(city);
    REQUIRE(outpost);
    monster->any.group = 5; /* not the monsters' group: nothing */
    CHECK(city->see(guard.as_npc(), monster) == 0);
    CHECK(told(ear).empty());

    monster->any.group = 27;
    world.globals->ticker = minutes(10);
    CHECK(city->see(guard.as_npc(), monster) == 0);
    std::vector<std::string> lines = told(ear);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].find("approaching the city") != std::string::npos);
    CHECK(guard->npc_state.shout_time == world.globals->ticker);

    world.globals->ticker += minutes(2); /* too soon */
    CHECK(city->see(guard.as_npc(), monster) == 0);
    CHECK(told(ear).empty());
    world.globals->ticker += minutes(2); /* now */
    CHECK(outpost->see(guard.as_npc(), monster) == 0);
    lines = told(ear);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].find("approaching the outpost") != std::string::npos);
}

TEST_CASE("NPCs with groups to attack make enemies of players who are not in them, and say so")
{
    BlankWorld w;
    Character thug = make_npc({.name = "Thug", .x = ARENA_X, .y = ARENA_Y});
    Character player = make_player({.name = "P", .x = ARENA_X + 2, .y = ARENA_Y});

    thug->npc.attack_groups[0] = 5;
    player->any.group = 9;
    const NpcBrain &brain = npc_brain(thug);

    CHECK(brain.on_see(thug.as_npc(), player) == 1);
    bool listed = false;

    for (int n = 0; n < ENEMIES; n++) {
        listed = listed || thug->npc_state.enemies[n] == (int)(player.nr() | (player.identity() << 16));
    }
    CHECK(listed);
}

TEST_CASE("creating characters: the number is the lowest free one, and what it was doing is forgotten")
{
    BlankWorld w;

    define_char_template(TEMPLATE, {});
    struct character &t = world.char_templates[TEMPLATE];
    t.attack_cn = 7;
    t.skill_nr = 8;
    t.walking = 1;
    t.goto_x = 9;
    t.use_nr = 10;
    t.misc_action = 11;
    t.stunned = 12;
    t.retry = 13;
    t.dir = DX_UP;
    t.spell[0] = 77;
    t.spell[MAXSPELL - 1] = 78;

    Character a = Character::create(TEMPLATE, 0), b = Character::create(TEMPLATE, 0);
    REQUIRE(a);
    CHECK(a.nr() == 1);
    CHECK(b.nr() == 2);
    a->used = USE_EMPTY;
    Character again = Character::create(TEMPLATE, 0);
    CHECK(again.nr() == 1); /* a free number inside the table is used before the end */
    CHECK(again->attack_cn == 0);
    CHECK(again->skill_nr == 0);
    CHECK_FALSE(again.is_walking());
    CHECK(again->use_nr == 0);
    CHECK(again->misc_action == 0);
    CHECK(again->stunned == 0);
    CHECK(again->retry == 0);
    CHECK(again->dir == DX_DOWN);
    CHECK(again->spell[0] == 0);
    CHECK(again->spell[MAXSPELL - 1] == 0);
}

TEST_CASE("creating characters: every slot of the template's inventory and worn items is made, the first and the last "
          "too")
{
    BlankWorld w;

    define_item_template(IT_REDFLOWER, {.name = "flower"});
    define_char_template(TEMPLATE, {});
    struct character &t = world.char_templates[TEMPLATE];
    for (int n : {0, MAXINV - 1}) {
        t.item[n] = IT_REDFLOWER;
    }
    for (int n : {0, MAXWORN - 1}) {
        t.worn[n] = IT_REDFLOWER;
    }
    Character c = Character::create(TEMPLATE, 1);

    REQUIRE(c);
    for (int n : {0, MAXINV - 1}) {
        REQUIRE(c->item[n] != 0);
        CHECK(Item(c->item[n])->carried == (unsigned)c.nr());
    }
    for (int n : {0, MAXWORN - 1}) {
        REQUIRE(c->worn[n] != 0);
        CHECK(Item(c->worn[n])->carried == (unsigned)c.nr());
    }
}

TEST_CASE("creating characters: names are made of syllables, start with a capital, and are never too long")
{
    BlankWorld w;
    int with_vowel_end = 0;

    define_char_template(TEMPLATE, {});
    srandom(9);
    for (int n = 0; n < 600; n++) {
        Character c = Character::create(TEMPLATE, 0);
        const std::string name = c->name;

        REQUIRE(c);
        REQUIRE(name.size() >= 4);
        CHECK(name.size() < 20);
        CHECK(isupper((unsigned char)name[0]));
        for (size_t i = 1; i < name.size(); i++) {
            CHECK(islower((unsigned char)name[i]));
        }
        with_vowel_end += strchr("aeiou", name.back()) != nullptr;
        c->used = USE_EMPTY;
    }
    CHECK(with_vowel_end > 150); /* about half carry the extra vowel; the others end in their last syllable */
    CHECK(with_vowel_end < 450);
}

TEST_CASE("destroying a character's items: every slot, the first and the last, and no harm from numbers that are no "
          "items")
{
    BlankWorld w;
    Character c = make_player({.name = "P"});
    std::vector<Item> all;

    auto put = [&](unsigned &slot, int n) {
        Item it = make_item({.name = "x", .x = ARENA_X + 6, .y = ARENA_Y + 10 + n});

        world.map[it->x + it->y * MAPX].it = 0;
        slot = (unsigned)it.nr();
        all.push_back(it);
    };
    int n = 0;
    for (int i : {0, MAXINV - 1}) {
        put(c->item[i], n++);
    }
    for (int i : {0, MAXWORN - 1}) {
        put(c->worn[i], n++);
    }
    for (int i : {0, MAXSPELL - 1}) {
        put(c->spell[i], n++);
    }
    for (int i : {0, MAXDEPOT - 1}) {
        put(c->depot[i], n++);
    }
    c->item[5] = 0x40000000; /* markers and money are not items: the slot is cleared, nothing else is touched */
    c->worn[5] = 0x40000000;
    c->spell[5] = 0x40000000;
    c->depot[5] = 0x40000000;

    c.destroy_items();
    for (const Item &it : all) {
        CHECK(it->used == USE_EMPTY);
    }
    CHECK(c->item[5] == 0);
    CHECK(c->worn[5] == 0);
    CHECK(c->spell[5] == 0);
    CHECK(c->depot[5] == 0);
    CHECK(c->item[0] == 0);
    CHECK(c->item[MAXINV - 1] == 0);
    CHECK(c->worn[MAXWORN - 1] == 0);
    CHECK(c->spell[MAXSPELL - 1] == 0);
    CHECK(c->depot[MAXDEPOT - 1] == 0);
}

TEST_CASE("destroying a character's items: the item with the lowest number goes too")
{
    BlankWorld w;
    Character c = make_player({.name = "P"});
    Item first = make_item({.name = "first", .x = ARENA_X + 6, .y = ARENA_Y});

    CHECK(first.nr() == 1);
    world.map[first->x + first->y * MAPX].it = 0;
    c->worn[3] = (unsigned)first.nr();
    c.destroy_items();
    CHECK(first->used == USE_EMPTY);
    CHECK(c->worn[3] == 0);
    c->spell[3] = 1;
    first->used = USE_ACTIVE;
    c.destroy_items();
    CHECK(first->used == USE_EMPTY);
    c->depot[3] = 1;
    first->used = USE_ACTIVE;
    c.destroy_items();
    CHECK(first->used == USE_EMPTY);
}

TEST_CASE("taking and releasing: items in the first slots, and what they remember of the map")
{
    BlankWorld w;
    Character c = make_player({.name = "P"});
    Item a = make_item({.name = "a", .x = ARENA_X + 5, .y = ARENA_Y}),
         b = make_item({.name = "b", .x = ARENA_X + 6, .y = ARENA_Y});

    world.map[a->x + a->y * MAPX].it = 0;
    world.map[b->x + b->y * MAPX].it = 0;
    c->item[0] = (unsigned)a.nr();
    c->worn[0] = (unsigned)b.nr();
    a->x = b->x = 17;
    a->y = b->y = 18;
    a->carried = b->carried = (unsigned)c.nr();

    REQUIRE(c.release(a)); /* the backpack's first slot */
    CHECK(c->item[0] == 0);
    CHECK(a->x == 0);
    CHECK(a->y == 0);
    REQUIRE(c.release(b)); /* the first worn slot */
    CHECK(c->worn[0] == 0);
    CHECK(b->x == 0);
    CHECK(b->y == 0);
}

TEST_CASE("teleporting characters: they are seen to leave and to arrive")
{
    BlankWorld w;
    Character c = make_player({.name = "P"});

    CHECK(c.teleport_to(ARENA_X + 30, ARENA_Y));
    CHECK(c->x == ARENA_X + 30);
    CHECK(c->y == ARENA_Y);
    CHECK(pictures_at(ARENA_X, ARENA_Y) == std::vector<int>{SPELL_VISUAL_TELEPORT_LEAVE});
    CHECK(pictures(c) == std::vector<int>{SPELL_VISUAL_RECALL_ARRIVE});
}

TEST_CASE("transferring characters: not for a number that is no place, and what it was doing is forgotten")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat", .x = ARENA_X, .y = ARENA_Y});

    c->skill_nr = 4;
    CHECK_FALSE(c.transfer_to(-5, 10));
    CHECK_FALSE(c.transfer_to(10, MAPY));
    CHECK(c->x == ARENA_X);
    CHECK(c->skill_nr == 4); /* untouched when refused */
    CHECK_FALSE(Character().transfer_to(ARENA_X + 5, ARENA_Y));
    REQUIRE(c.transfer_to(ARENA_X + 5, ARENA_Y));
    CHECK(c->skill_nr == 0);
}

TEST_CASE(
        "creating items: new numbers come from a list of the lowest free ones, which is made anew only when it is used "
        "up")
{
    BlankWorld w;
    constexpr int LIST = 32; /* how many numbers it holds */
    auto next = [] {
        return Item::create(FIXTURE_ITEM_TEMPLATE).nr();
    };

    define_item_template(FIXTURE_ITEM_TEMPLATE, {.name = "thing"});
    Item(3)->used = Item(5)->used = USE_ACTIVE; /* taken already */
    game().item_pool.init();
    CHECK(next() == 1);
    CHECK(next() == 2);
    CHECK(next() == 4);
    Item(1)->used = USE_EMPTY;  /* free again, but not on the list */
    Item(6)->used = USE_ACTIVE; /* on the list, but taken by somebody else */
    CHECK(next() == 7);
    for (int n = 8; n <= LIST + 2; n++) {
        CHECK(next() == n);
    }
    /* the list of 32 is used up: a new one is made, and (legacy) its last number is given out first */
    CHECK(next() == LIST + 2 + LIST - 1);
    CHECK(next() == 1);
    CHECK(next() == LIST + 3);
}

TEST_CASE("creation: create_or_log makes the item, or logs where it failed")
{
    BlankWorld w;

    define_item_template(IT_BLANK, {.name = "blank"});
    {
        LogTo log("create.log");

        Item made = Item::create_or_log(IT_BLANK, "made here");
        REQUIRE(made);
        CHECK(v(made->temp) == IT_BLANK);

        CHECK(!Item::create_or_log(0, "a test"));
        CHECK(!Item::create_or_log(MAXTITEM, "the end"));
    }
    std::string text = read_file("create.log");
    CHECK(text.find("made here") == std::string::npos);
    CHECK(text.find("god_create_item failed in a test\n") != std::string::npos);
    CHECK(text.find("god_create_item failed in the end\n") != std::string::npos);
}
