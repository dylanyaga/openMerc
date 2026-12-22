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
 * Chests, gold chests, treasure chests, tombstones, trash cans, water pots,
 * stone piles and candles (items/kinds/create.cpp), each by what it hands
 * out or takes, on a blank world.
 */
#include "testutil.h"

#include <ctype.h>
#include <string.h>

#include <set>
#include <string>

#include "core/server.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"
#include "game/items/kinds/kinds.h"

#include "fixture.h"

namespace {

const int GOODS = FIXTURE_ITEM_TEMPLATE - 1; /* what a chest hands out */

std::string all_told(Listener &l)
{
    std::string all;

    for (const std::string &line : told(l)) {
        all += line;
    }
    return all;
}

bool has(const std::string &text, const char *part)
{
    return text.find(part) != std::string::npos;
}

struct Finder {
    Listener ear{MAXPLAYER - 1};
    Character c;

    explicit Finder(const CharSpec &spec = {}) : c(make_player(spec))
    {
        ear.attach(c.nr());
        told(ear);
    }
    std::string heard()
    {
        return all_told(ear);
    }
    int count_of(int temp)
    {
        int n = 0;

        for (auto [slot, it] : c.inventory()) {
            if (it->temp == temp) {
                n++;
            }
        }
        return n;
    }
};

Item fixture_at(int driver, int x, int y)
{
    return make_item({.name = "chest", .flags = IF_USE | IF_USESPECIAL, .driver = driver, .x = x, .y = y});
}

int use(Character c, Item it)
{
    return item_kind(it->driver).use(c, it);
}

void fill_pack(Character c)
{
    for (int n = 0; n < MAXINV; n++) {
        carry_item(c, Carried::pack, n, {.name = "filler"});
    }
}

} // namespace

TEST_CASE("chests: using one hands out its item and tells so, and one that is switched on gives nothing")
{
    BlankWorld w;
    Finder v;

    define_item_template(GOODS, {.name = "goods", .flags = IF_TAKE});
    Item chest = fixture_at(IDR_CREATEITEM, 10, 10);

    CreateData(chest).set_template_nr(GOODS);
    CHECK(use(v.c, chest) == 1);
    CHECK(v.count_of(GOODS) == 1);
    CHECK(has(v.heard(), "You got a goods."));

    chest->active = 1;
    CHECK(use(v.c, chest) == 0);
    CHECK(v.count_of(GOODS) == 1);
}

TEST_CASE("chests: a template number outside the table gives nothing")
{
    BlankWorld w;
    Finder v;
    Item chest = fixture_at(IDR_CREATEITEM, 10, 10);

    CreateData(chest).set_template_nr(0);
    CHECK(use(v.c, chest) == 0);
    CreateData(chest).set_template_nr(MAXTITEM);
    CHECK(use(v.c, chest) == 0);
}

TEST_CASE("chests: with a full pack the user is told and the item is gone")
{
    BlankWorld w;
    Finder v;

    define_item_template(GOODS, {.name = "goods", .flags = IF_TAKE});
    Item chest = fixture_at(IDR_CREATEITEM, 10, 10);

    CreateData(chest).set_template_nr(GOODS);
    fill_pack(v.c);
    CHECK(use(v.c, chest) == 0);
    CHECK(has(v.heard(), "Your backpack is full, so you can't take the goods."));
    CHECK(v.count_of(GOODS) == 0);
}

TEST_CASE("personal chests: the item made is bound to the taker and carries his name in its description")
{
    BlankWorld w;
    Finder v({.name = "Owner"});

    define_item_template(GOODS, {.name = "goods", .flags = IF_TAKE});
    Item chest = fixture_at(IDR_PERSONALCHEST, 10, 10);

    CreateData(chest).set_template_nr(GOODS);
    CreateData(chest).set_personal(1);
    CHECK(use(v.c, chest) == 1);
    Item made;

    for (auto [slot, it] : v.c.inventory()) {
        made = it;
    }
    REQUIRE(made);
    CHECK(PersonalData(made).owner() == (unsigned)v.c.nr());
    CHECK(has(v.heard(), "You feel yourself form a magical connection with the goods."));
    CHECK(std::string(made->description).find("Engraved in it are the letters \"Owner\".") != std::string::npos);
}

TEST_CASE("personal chests: without the personal flag, or as an ordinary chest, nothing is bound")
{
    BlankWorld w;
    Finder v;

    define_item_template(GOODS, {.name = "goods", .flags = IF_TAKE});
    Item chest = fixture_at(IDR_PERSONALCHEST, 10, 10);
    Item plain = fixture_at(IDR_CREATEITEM, 11, 10);

    CreateData(chest).set_template_nr(GOODS);
    CreateData(plain).set_template_nr(GOODS);
    CreateData(plain).set_personal(1);
    CHECK(use(v.c, chest) == 1);
    CHECK(use(v.c, plain) == 1);
    CHECK_FALSE(has(v.heard(), "magical connection"));
}

TEST_CASE("the silver candle trigger: taking from it makes watchers notice the taker")
{
    BlankWorld w;
    Finder v;
    Character guard = make_npc({.name = "Guard", .x = ARENA_X + 3});

    guard->any.group = 5;
    guard->npc.special_sub = NSS_FLAME; /* the kind that takes the one who hit it for an enemy */
    define_item_template(GOODS, {.name = "goods", .flags = IF_TAKE});
    Item trap = fixture_at(IDR_ATTACKTRIGGER, ARENA_X + 2, ARENA_Y);

    CreateData(trap).set_template_nr(GOODS);
    CHECK(use(v.c, trap) == 1);
    CHECK(v.count_of(GOODS) == 1);
    tick(2);
    bool enemy = false;
    const int idx = v.c.nr() | (v.c.identity() << 16);

    for (int n = 0; n < ENEMIES; n++) {
        enemy = enemy || guard->npc_state.enemies[n] == idx;
    }
    CHECK(enemy);
}

TEST_CASE("gold chests: using one gives its gold, in coins of a hundred, and a switched-on one nothing")
{
    BlankWorld w;
    Finder v;
    Item chest = fixture_at(IDR_GOLDCHEST, 10, 10);

    GoldChestData(chest).set_amount(25);
    v.c->gold = 7;
    CHECK(use(v.c, chest) == 1);
    CHECK(v.c->gold == 7 + 2500);
    CHECK(has(v.heard(), "You got a 25G."));
    chest->active = 1;
    CHECK(use(v.c, chest) == 0);
    CHECK(v.c->gold == 7 + 2500);
}

TEST_CASE("treasure chests: it gives one of the templates in its slots, never beyond the first empty slot")
{
    BlankWorld w;
    Finder v;
    const int a = GOODS, b = GOODS - 1, c = GOODS - 2;

    define_item_template(a, {.name = "alpha", .flags = IF_TAKE});
    define_item_template(b, {.name = "beta", .flags = IF_TAKE});
    define_item_template(c, {.name = "gamma", .flags = IF_TAKE});
    std::set<int> seen;

    for (int round = 0; round < 40; round++) {
        Item chest = fixture_at(IDR_TREASURECHEST, 10 + round, 10);

        chest->data[0] = (unsigned)a;
        chest->data[1] = (unsigned)b;
        chest->data[2] = 0;
        chest->data[3] = (unsigned)c; /* behind the gap: never chosen */
        CHECK(use(v.c, chest) == 1);
        for (auto [slot, it] : v.c.inventory()) {
            seen.insert(it->temp);
            v.c->item[slot] = 0;
            it->used = USE_EMPTY;
        }
    }
    CHECK(seen.count(a) == 1);
    CHECK(seen.count(b) == 1);
    CHECK(seen.count(c) == 0);
}

TEST_CASE("treasure chests: an empty chest, a switched-on chest and a bad number give nothing; a full pack is told")
{
    BlankWorld w;
    Finder v;

    define_item_template(GOODS, {.name = "goods", .flags = IF_TAKE});
    Item chest = fixture_at(IDR_TREASURECHEST, 10, 10);

    CHECK(use(v.c, chest) == 0);
    chest->data[0] = MAXTITEM + 5;
    CHECK(use(v.c, chest) == 0);
    chest->data[0] = (unsigned)GOODS;
    chest->active = 1;
    CHECK(use(v.c, chest) == 0);
    chest->active = 0;
    fill_pack(v.c);
    CHECK(use(v.c, chest) == 0);
    CHECK(has(v.heard(), "Your backpack is full, so you can't take anything."));
}

TEST_CASE("treasure chests: armour and helmets come out as made-up special items with their template number cleared")
{
    BlankWorld w;
    Finder v;

    define_item_template(IT_BRONZE_HELMET, {.name = "bronze helmet", .flags = IF_TAKE});
    Item chest = fixture_at(IDR_TREASURECHEST, 10, 10);

    chest->data[0] = IT_BRONZE_HELMET;
    CHECK(use(v.c, chest) == 1);
    Item made;

    for (auto [slot, it] : v.c.inventory()) {
        made = it;
    }
    REQUIRE(made);
    CHECK(made->temp == 0);
}

TEST_CASE(
        "tombstones: the owner and anyone may look into a grave nobody owns; others are turned away and the owner told")
{
    BlankWorld w;
    Finder v({.name = "Robber"});
    Character owner = make_player({.name = "Owner", .x = ARENA_X + 10});
    Listener owner_ear(MAXPLAYER - 2);

    owner_ear.attach(owner.nr());
    Character body = make_npc({.name = "Body", .flags = CF_BODY, .x = ARENA_X + 1});
    Item tomb = fixture_at(IDR_TOMB, ARENA_X + 2, ARENA_Y + 5);

    TombData(tomb).set_body(body.nr());
    body->corpse.owner = (unsigned short)owner.nr();
    body->used = USE_ACTIVE;
    CHECK(use(v.c, tomb) == 0);
    CHECK(has(v.heard(), "This is Owner's grave, not yours."));
    const std::string owner_told = all_told(owner_ear);

    CHECK(has(owner_told, "Robber just tried to search your grave."));
    CHECK(has(owner_told, "#ALLOW"));

    owner->player.allowed_looter = (unsigned short)v.c.nr();
    CHECK(use(v.c, tomb) == 1);
    CHECK(has(v.heard(), "You search the remains of"));

    owner->player.allowed_looter = 0;
    body->corpse.owner = 0;
    CHECK(use(v.c, tomb) == 1);
}

TEST_CASE("tombstones: the owner searches his own grave")
{
    BlankWorld w;
    Finder v({.name = "Owner"});
    Character body = make_npc({.name = "Body", .flags = CF_BODY, .x = ARENA_X + 1});
    Item tomb = fixture_at(IDR_TOMB, ARENA_X + 2, ARENA_Y + 5);

    TombData(tomb).set_body(body.nr());
    body->corpse.owner = (unsigned short)v.c.nr();
    CHECK(use(v.c, tomb) == 1);
    CHECK(has(v.heard(), "You search the remains of"));
}

TEST_CASE("trash cans: they take a coin purse or an item, say what went, and ask for something when the hand is empty")
{
    BlankWorld w;
    Finder v;
    Item can = fixture_at(IDR_TRASHCAN, 10, 10);

    CHECK(use(v.c, can) == 0);
    CHECK(has(v.heard(), "you could dispose of unwanted items"));

    v.c.hand().hold_money(12345);
    CHECK(use(v.c, can) == 1);
    CHECK(has(v.heard(), "You disposed of 123 gold and 45 silver."));
    CHECK(v.c.hand().empty());

    Item junk = carry_item(v.c, Carried::hand, 0, {.name = "junk"});

    CHECK(use(v.c, can) == 1);
    CHECK(has(v.heard(), "You disposed of the junk."));
    CHECK(junk->used == USE_EMPTY);
    CHECK(v.c.hand().empty());
}

TEST_CASE("water pots: the item they need in the hand turns into what they make; anything else, or nothing, does not")
{
    BlankWorld w;
    Finder v;
    const int needs = GOODS - 1, makes = GOODS - 2;

    define_item_template(needs, {.name = "empty flask", .flags = IF_TAKE});
    define_item_template(makes, {.name = "full flask", .flags = IF_TAKE});
    Item pot = fixture_at(IDR_WATERPOT, 10, 10);

    WaterPotData(pot).set_needs(needs);
    WaterPotData(pot).set_template_nr(makes);
    CHECK(use(v.c, pot) == 0); /* empty hand */

    Item wrong = carry_item(v.c, Carried::hand, 0, {.name = "wrong"});

    CHECK(use(v.c, pot) == 0);
    CHECK(wrong->used == USE_ACTIVE);
    v.c.hand().clear();

    Item flask = Item::create(needs);

    flask->carried = (unsigned)v.c.nr();
    v.c.hand().hold(flask);
    pot->active = 1;
    CHECK(use(v.c, pot) == 0);
    pot->active = 0;
    CHECK(use(v.c, pot) == 1);
    CHECK(flask->used == USE_EMPTY);
    CHECK(v.c.hand().empty());
    CHECK(v.count_of(makes) == 1);
    CHECK(has(v.heard(), "You got a full flask."));
}

TEST_CASE("water pots: a full pack keeps the flask in the hand and the pot unused")
{
    BlankWorld w;
    Finder v;
    const int needs = GOODS - 1, makes = GOODS - 2;

    define_item_template(needs, {.name = "empty flask", .flags = IF_TAKE});
    define_item_template(makes, {.name = "full flask", .flags = IF_TAKE});
    Item pot = fixture_at(IDR_WATERPOT, 10, 10);

    WaterPotData(pot).set_needs(needs);
    WaterPotData(pot).set_template_nr(makes);
    Item flask = Item::create(needs);

    flask->carried = (unsigned)v.c.nr();
    v.c.hand().hold(flask);
    fill_pack(v.c);
    CHECK(use(v.c, pot) == 0);
    CHECK(flask->used == USE_ACTIVE);
    CHECK(v.c.hand().holds(flask));

    WaterPotData(pot).set_template_nr(0);
    CHECK(use(v.c, pot) == 0);
}

TEST_CASE("stone piles: using one removes it, and what turns up comes from the table row of its level")
{
    const int level_rows[3][5] = {{361, 339, 342, 345, 359}, {361, 340, 343, 346, 371}, {360, 341, 344, 347, 372}};
    const int extra[3] = {0, 0, 0};

    (void)extra;
    for (int level = 0; level < 3; level++) {
        BlankWorld w;
        Finder v;
        std::set<int> allowed;

        for (int t : level_rows[level]) {
            allowed.insert(t);
        }
        allowed.insert(487);
        allowed.insert(488);
        allowed.insert(489);
        for (int t : {339, 340, 341, 342, 343, 344, 345, 346, 347, 359, 360, 361, 371, 372, 487, 488, 489}) {
            const bool takes = !(t == 359 || t == 371 || t == 372 || t == 487 || t == 488 || t == 489);

            define_item_template(t, {.name = "find", .flags = takes ? (unsigned long long)IF_TAKE : 0ULL});
        }
        int found = 0;

        INFO(level);
        for (int round = 0; round < 80; round++) {
            Item pile = fixture_at(IDR_STONEPILE, 10 + round, 10);

            StonePileData(pile).set_level(level);
            CHECK(use(v.c, pile) == 1);
            CHECK(pile->used == USE_EMPTY);
            CHECK(Tile::at(10 + round, 10)->it != (unsigned)pile.nr());
        }
        for (auto [slot, it] : v.c.inventory()) {
            found++;
            CHECK(allowed.count(it->temp) == 1);
        }
        for (Item it : Item::all()) {
            if (it->used == USE_ACTIVE && it->x == 0 && !it->carried) {
                continue;
            }
        }
        CHECK(found > 0);
    }
}

TEST_CASE("stone piles: a switched-on pile is left alone")
{
    BlankWorld w;
    Finder v;
    Item pile = fixture_at(IDR_STONEPILE, 10, 10);

    pile->active = 1;
    CHECK(use(v.c, pile) == 0);
    CHECK(pile->used == USE_ACTIVE);
}

TEST_CASE("candles: using one lights it for its duration, and a candle already alight is not relit")
{
    BlankWorld w;
    Finder v;
    Item candle = make_item({.name = "candle",
                             .flags = IF_USE | IF_USESPECIAL | IF_USEACTIVATE,
                             .driver = IDR_CANDLE,
                             .x = 10,
                             .y = 10});

    candle->duration = 500;
    candle.use(v.c, true);
    CHECK(candle->active == 500u);
    candle->active = 40;
    candle.use(v.c, true);
    CHECK(candle->active == 40u);
}

TEST_CASE("treasure chests: a template that cannot be made leaves the chest empty-handed, and it says so")
{
    BlankWorld w;
    Finder v;
    Item chest = fixture_at(IDR_TREASURECHEST, 10, 10);

    chest->data[0] = IT_BRONZE_HELMET; /* no template for it on a blank world */
    CHECK(use(v.c, chest) == 1);
    CHECK(has(v.heard(), "It's empty..."));
    CHECK(v.count_of(IT_BRONZE_HELMET) == 0);
}

TEST_CASE("special items: every kind of armour piece gets its own sprite, a name with a prefix and a suffix, and one "
          "bonus")
{
    struct Row {
        int temp, sprite;
    };
    const Row rows[] = {{IT_BRONZE_HELMET, 840},  {IT_BRONZE_ARMOR, 845},     {IT_STEEL_HELMET, 830},
                        {IT_STEEL_ARMOR, 835},    {IT_GOLDEN_HELMET, 870},    {IT_GOLDEN_ARMOR, 875},
                        {IT_CRYSTAL_HELMET, 850}, {IT_CRYSTAL_ARMOR, 855},    {IT_TITANIUM_HELMET, 860},
                        {IT_TITANIUM_ARMOR, 865}, {IT_EMERALD_HELMET, 16860}, {IT_EMERALD_ARMOR, 16865}};

    for (const Row &r : rows) {
        BlankWorld w;

        define_item_template(r.temp, {.name = "plate", .flags = IF_TAKE, .sprite = 7});
        const int in = create_special_item(r.temp);

        INFO(r.temp);
        REQUIRE(in != 0);
        Item it(in);

        CHECK(it->temp == 0);
        CHECK(it->sprite[0] == r.sprite);
        CHECK(it->max_damage == 0u);
        CHECK(std::string(it->name).find("late") != std::string::npos);
        CHECK(std::string(it->name)[0] == std::toupper(std::string(it->name)[0]));
    }

    /* an item that is none of them keeps its own picture */
    BlankWorld w;

    define_item_template(GOODS, {.name = "plain", .flags = IF_TAKE, .sprite = 7});
    CHECK(Item(create_special_item(GOODS))->sprite[0] == 7);
    CHECK(create_special_item(GOODS - 1) == 0); /* no such template */
}

TEST_CASE("special items: the prefix and suffix each come with their own bonus, doubled by Godly")
{
    struct Suffix {
        const char *text;
        int attrib; /* AT_*, or -1 */
        int mana, hp, armor;
    };
    const Suffix suffixes[] = {
            {" of the Lion", AT_BRAVE, 0, 0, 0},  {" of the Snake", AT_WILL, 0, 0, 0}, {" of the Owl", AT_INT, 0, 0, 0},
            {" of the Weasel", AT_AGIL, 0, 0, 0}, {" of the Bear", AT_STREN, 0, 0, 0}, {" of Magic", -1, 10, 0, 0},
            {" of Life", -1, 0, 10, 0},           {" of Defence", -1, 0, 0, 2},
    };
    std::set<std::string> suffixes_seen, prefixes_seen;

    BlankWorld w;

    define_item_template(IT_STEEL_ARMOR, {.name = "plate", .flags = IF_TAKE});
    for (int n = 0; n < 400; n++) {
        Item it(create_special_item(IT_STEEL_ARMOR));

        REQUIRE(it);
        const std::string name = it->name;
        const int mul = name.rfind("Godly ", 0) == 0 ? 2 : 1;

        if (name.rfind("Godly ", 0) == 0) {
            prefixes_seen.insert("Godly");
        } else if (name.rfind("Shining ", 0) == 0) {
            prefixes_seen.insert("Shining");
            CHECK(it->light[0] == 10);
        } else {
            prefixes_seen.insert("");
            CHECK(it->light[0] == 0);
        }
        for (const Suffix &s : suffixes) {
            if (name.size() >= strlen(s.text) &&
                name.compare(name.size() - strlen(s.text), strlen(s.text), s.text) == 0) {
                suffixes_seen.insert(s.text);
                if (s.attrib >= 0) {
                    CHECK(it->attrib[s.attrib][IB_WORN] == 4 * mul);
                }
                CHECK(it->mana[IB_WORN] == s.mana * mul);
                CHECK(it->hp[IB_WORN] == s.hp * mul);
                CHECK(it->armor[0] == s.armor * mul);
            }
        }
        /* only the name has its first letter made a capital: the reference and description keep the template's */
        std::string plain = name;

        if (name.rfind("Godly ", 0) != 0 && name.rfind("Shining ", 0) != 0) {
            plain[0] = (char)tolower(plain[0]);
        }
        CHECK(std::string(it->reference) == plain);
        CHECK(std::string(it->description) == "A " + plain + ".");
        it->used = USE_EMPTY;
    }
    CHECK(suffixes_seen.size() == 8u);
    CHECK(prefixes_seen.size() == 3u);
}

TEST_CASE("stone piles: a luckless finder finds less often than a lucky one")
{
    int finds[3] = {0, 0, 0};
    const int lucks[3] = {0, -2000, -10000};

    for (int k = 0; k < 3; k++) {
        BlankWorld w;
        Finder v;

        for (int t : {339, 340, 341, 342, 343, 344, 345, 346, 347, 359, 360, 361, 371, 372, 487, 488, 489}) {
            define_item_template(t, {.name = "find", .flags = IF_TAKE});
        }
        v.c->luck = lucks[k];
        for (int round = 0; round < 300; round++) {
            Item pile = fixture_at(IDR_STONEPILE, 10 + round % 200, 10 + round / 200);

            StonePileData(pile).set_level(0);
            CHECK(use(v.c, pile) == 1);
            for (auto [slot, it] : v.c.inventory()) {
                finds[k]++;
                v.c->item[slot] = 0;
                it->used = USE_EMPTY;
            }
        }
    }
    CHECK(finds[0] > finds[1]);
    CHECK(finds[1] > finds[2]);
    CHECK(finds[2] > 0);
}

TEST_CASE("chests: any of the ten slots of a treasure chest can be the one given")
{
    BlankWorld w;
    Finder v;
    std::set<int> seen;

    for (int k = 0; k < 10; k++) {
        define_item_template(GOODS - k, {.name = "goods", .flags = IF_TAKE});
    }
    for (int round = 0; round < 300; round++) {
        Item chest = fixture_at(IDR_TREASURECHEST, 10 + round % 100, 10 + round / 100);

        for (int k = 0; k < 10; k++) {
            chest->data[k] = (unsigned)(GOODS - k);
        }
        use(v.c, chest);
        for (auto [slot, it] : v.c.inventory()) {
            seen.insert(it->temp);
            v.c->item[slot] = 0;
            it->used = USE_EMPTY;
        }
    }
    CHECK(seen.size() == 10u);
}

TEST_CASE("personal chests: a description that would not fit in two hundred characters with the engraving is left as "
          "it was")
{
    for (int fits = 0; fits < 2; fits++) {
        BlankWorld w;
        Finder v({.name = "Owner"});
        const std::string engraving = " Engraved in it are the letters \"Owner\".";
        const size_t length = (fits ? 199u : 200u) - engraving.size();

        define_item_template(GOODS, {.name = "goods", .flags = IF_TAKE});
        copy_text(world.item_templates[GOODS].description, std::string(length, 'x').c_str());
        Item chest = fixture_at(IDR_PERSONALCHEST, 10, 10);

        CreateData(chest).set_template_nr(GOODS);
        CreateData(chest).set_personal(1);
        INFO(fits);
        CHECK(use(v.c, chest) == 1);
        Item made;

        for (auto [slot, it] : v.c.inventory()) {
            made = it;
        }
        REQUIRE(made);
        CHECK((std::string(made->description).find("Engraved") != std::string::npos) == (fits == 1));
    }
}
