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
 * The shrines, the shrine of change, the Seyan'Du shrines, the shrines of
 * the eighth labyrinth part and the staff of kill undead
 * (items/kinds/shrines.cpp), each by what it does to the one who uses it,
 * on a blank world.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "Common/spell_visuals.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "game/items/kinds/kinds.h"

#include "fixture.h"

namespace {

const int FAR_PLACE_X = 600, FAR_PLACE_Y = 600;

struct Worshipper {
    Listener ear{MAXPLAYER - 1};
    Character c;

    explicit Worshipper(const CharSpec &spec = {}) : c(make_player(spec))
    {
        ear.attach(c.nr());
        told(ear);
    }
    std::string heard()
    {
        return all_told(ear);
    }
};

Item shrine_item(int driver)
{
    int x = 10;

    while (Tile::at(x, 10)->it) {
        x++;
    }
    return make_item({.name = "shrine", .flags = IF_USE | IF_USESPECIAL, .driver = driver, .x = x, .y = 10});
}

int use(Character c, Item it)
{
    return item_kind(it->driver).use(c, it);
}

/* what the shrine asks for by a character's rank (the code's: (rank+1)^3 * 4) */
int asked(Character c)
{
    int r = c.rank() + 1;

    return r * r * r * 4;
}

} // namespace

TEST_CASE("shrines: with nothing in the hand the shrine only hints at a present, and takes nothing")
{
    BlankWorld w;
    Worshipper v;
    Item it = shrine_item(IDR_SHRINE);

    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "it would be apropriate to give the gods a present"));
}

TEST_CASE("shrines: an offering of coins is graded by what the rank asks, and luck rises by the multiple")
{
    struct Row {
        int times; /* the offering in multiples of what the rank asks */
        const char *words;
        int luck_low, luck_high;
    };
    const Row rows[] = {
            {1, "The gods accepted your offer.", 1, 2},
            {2, "The gods deemed your offer apropriate.", 2, 4},
            {4, "The gods are pleased with your offer.", 4, 8},
            {8, "The gods are very pleased with your offer.", 8, 16},
            {16, "The gods love your offer.", 16, 32},
            {32, "The gods love your offer very much.", 32, 64},
            {64, "The gods are madly in love with your offer.", 64, 128},
    };

    for (const Row &r : rows) {
        BlankWorld w;
        Worshipper v;
        Item it = shrine_item(IDR_SHRINE);

        v.c->points_tot = 1000000;
        const int rank_cost = asked(v.c);

        INFO(r.times);
        v.c->luck = 0;
        v.c.hand().hold_money(rank_cost * r.times);
        CHECK(use(v.c, it) == 1);
        CHECK(has(v.heard(), r.words));
        CHECK(v.c->luck >= r.luck_low);
        CHECK(v.c->luck <= r.luck_high);
        CHECK(v.c.hand().empty());
    }
}

TEST_CASE("shrines: a poor offering angers, sneers or is only found cheap, and is gone all the same")
{
    struct Row {
        int divisor; /* offering = what the rank asks / divisor */
        const char *words;
        int luck_change;
    };
    const Row rows[] = {
            {50, "You have angered the gods with your unworthy gift.", -2},
            {8, "The gods sneer at your gift.", -1},
            {4, "The gods think you're cheap.", 0},
            {2, "You feel that it takes more than this to please the gods.", 0},
    };

    for (const Row &r : rows) {
        BlankWorld w;
        Worshipper v;
        Item it = shrine_item(IDR_SHRINE);

        v.c->points_tot = 1000000;
        INFO(r.divisor);
        v.c->luck = 500;
        v.c.hand().hold_money(asked(v.c) / r.divisor);
        use(v.c, it);
        CHECK(has(v.heard(), r.words));
        CHECK(v.c->luck == 500 + r.luck_change);
        CHECK(v.c.hand().empty());
    }
}

TEST_CASE("shrines: an item is offered at its value, four times a unique one, and is destroyed")
{
    BlankWorld w;
    Worshipper v;
    Item it = shrine_item(IDR_SHRINE);

    v.c->points_tot = 1000000;
    const int cost = asked(v.c);
    Item gift = carry_item(v.c, Carried::hand, 0, {.name = "gift", .flags = IF_TAKE, .value = (unsigned)cost});

    v.c->luck = 0;
    use(v.c, it);
    CHECK(gift->used == USE_EMPTY);
    CHECK(has(v.heard(), "The gods "));
    CHECK(v.c->luck >= 1);
    CHECK(v.c->luck <= 2);

    Item prize = carry_item(v.c, Carried::hand, 0, {.name = "prize", .flags = IF_TAKE, .value = (unsigned)cost});

    prize->flags |= IF_UNIQUE;
    v.c->luck = 0;
    use(v.c, it);
    CHECK(prize->used == USE_EMPTY);
    CHECK(v.c->luck >= 4);
    CHECK(v.c->luck <= 8);
}

TEST_CASE("shrines: a good offering refills a magician's mana, and says so only when it was short")
{
    BlankWorld w;
    Worshipper v;
    Item it = shrine_item(IDR_SHRINE);

    v.c->points_tot = 1000000;
    v.c->a_mana = 0;
    v.c.hand().hold_money(asked(v.c));
    use(v.c, it);
    CHECK(v.c->a_mana == v.c->mana[ST_TOTAL] * 1000);
    CHECK(has(v.heard(), "You feel the hand of the Goddess of Magic touch your mind."));

    v.c.hand().hold_money(asked(v.c));
    use(v.c, it);
    CHECK_FALSE(has(v.heard(), "Goddess of Magic"));

    /* a poor offering does not */
    v.c->a_mana = 0;
    v.c.hand().hold_money(1);
    use(v.c, it);
    CHECK(v.c->a_mana == 0);
}

TEST_CASE("shrines: what the gods feel about one depends on his luck")
{
    struct Row {
        int luck;
        const char *words;
    };
    const Row rows[] = {
            {-20000, "the gods are mad at you"},
            {-5, "the gods are angry at you"},
            {50, "the gods stance towards you is neutral"},
            {500, "the gods are pleased with you"},
            {5000, "the gods are very fond of you"},
    };

    for (const Row &r : rows) {
        BlankWorld w;
        Worshipper v;
        Item it = shrine_item(IDR_SHRINE);

        v.c->points_tot = 1000000;
        v.c->luck = r.luck;
        v.c.hand().hold_money(asked(v.c) / 4); /* sneer: luck - 1, which stays in the same band */
        use(v.c, it);
        INFO(r.luck);
        CHECK(has(v.heard(), r.words));
    }
}

namespace {

Item fire_point(Character holder, const char *text)
{
    Item p = carry_item(holder, Carried::hand, 0, {.name = "point"});

    copy_text(p->description, text);
    return p;
}

} // namespace

TEST_CASE("shrines: a fire point is counted and the shrine tells the ranking, with the first place")
{
    BlankWorld w;
    Worshipper v({.name = "Me"});
    Character top = make_player({.name = "Top", .x = ARENA_X + 5});
    Character same = make_player({.name = "Same", .x = ARENA_X + 6});
    Character low = make_player({.name = "Low", .x = ARENA_X + 7});
    make_player({.name = "Idle", .x = ARENA_X + 8});                 /* no points: not in the ranking */
    Character monster = make_npc({.name = "Rat", .x = ARENA_X + 9}); /* not a player */
    Item it = shrine_item(IDR_SHRINE);

    monster->player.fire_points = 99;

    top->player.fire_points = 9;
    same->player.fire_points = 4;
    low->player.fire_points = 1;
    v.c->player.fire_points = 3; /* 4 with this point: the same as "Same" */
    Item p = fire_point(v.c, "ONE FIRE POINT");

    CHECK(use(v.c, it) == 0);
    CHECK(p->used == USE_EMPTY);
    CHECK(v.c.hand().empty());
    CHECK(v.c->player.fire_points == 4);
    const std::string text = v.heard();

    CHECK(has(text, "One fire point accounted for. You now have 4 fire points."));
    CHECK(has(text, "Your rank is 2, there are 1 participating players of the same rank, 1 are worse."));
    CHECK(has(text, "First place holder is Top with 9 fire points."));
}

TEST_CASE("shrines: a fake point is refused and still taken, a lone player ranks first, and a shared first place is "
          "listed")
{
    BlankWorld w;
    Worshipper v({.name = "Me"});
    Item it = shrine_item(IDR_SHRINE);

    v.c->player.fire_points = 5;
    Item p = fire_point(v.c, "ONE FAKE POINT");

    use(v.c, it);
    CHECK(p->used == USE_EMPTY);
    CHECK(v.c->player.fire_points == 5);
    std::string text = v.heard();

    CHECK(has(text, "Err, that's a fake point. You have 5 fire points."));
    CHECK(has(text, "Your rank is 1 and 0 participating players are worse."));
    CHECK(has(text, "First place holder is Me with 5 fire points."));

    Character twin = make_player({.name = "Twin", .x = ARENA_X + 5});

    twin->player.fire_points = 5;
    fire_point(v.c, "ONE FAKE POINT");
    use(v.c, it);
    text = v.heard();
    CHECK(has(text, "First place is shared by 2 players, all with 5 fire points:"));
    CHECK(has(text, "Me\n"));
    CHECK(has(text, "Twin\n"));
}

/* ---- the shrine of change ---- */

namespace {

void define_classes()
{
    const struct {
        int temp;
        unsigned int kindred;
    } classes[] = {
            {CT_ARCHTEMPLAR_M, KIN_TEMPLAR | KIN_MALE}, {CT_ARCHTEMPLAR_F, KIN_TEMPLAR | KIN_FEMALE},
            {CT_ARCHHARAKIM_M, KIN_HARAKIM | KIN_MALE}, {CT_ARCHHARAKIM_F, KIN_HARAKIM | KIN_FEMALE},
            {CT_WARRIOR_M, KIN_MERCENARY | KIN_MALE},   {CT_WARRIOR_F, KIN_MERCENARY | KIN_FEMALE},
            {CT_SORCERER_M, KIN_MERCENARY | KIN_MALE},  {CT_SORCERER_F, KIN_MERCENARY | KIN_FEMALE},
    };

    for (const auto &k : classes) {
        define_char_template(k.temp, {.name = "Class", .kindred = k.kindred});
    }
}

Item potion(Character c, int temp)
{
    define_item_template(temp, {.name = "potion", .flags = IF_TAKE});
    Item p = Item::create(temp);

    p->carried = (unsigned)c.nr();
    c.hand().hold(p);
    return p;
}

} // namespace

TEST_CASE("the shrine of change: nothing or an unrelated item in the hand sends one to read the notes")
{
    BlankWorld w;
    Worshipper v;
    Item it = shrine_item(IDR_SHRINEOFCHANGE);

    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "Read the notes, my friend."));
    Item other = carry_item(v.c, Carried::hand, 0, {.name = "other"});

    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "Read the notes, my friend."));
    CHECK(other->used == USE_ACTIVE);
}

TEST_CASE("the shrine of change: a potion of life makes a templar or harakim archi-class once both attributes reach 90")
{
    struct Row {
        const char *who;
        unsigned int kindred;
        int a0, a1;    /* the two attributes that count */
        int want_temp; /* 0: no change */
        const char *words;
    };
    const Row rows[] = {
            {"templar man", KIN_TEMPLAR | KIN_MALE, 90, 90, CT_ARCHTEMPLAR_M, "become an Archtemplar. Congratulations"},
            {"templar woman", KIN_TEMPLAR | KIN_FEMALE, 90, 90, CT_ARCHTEMPLAR_F, "become an Archtemplar."},
            {"templar, agility short", KIN_TEMPLAR | KIN_MALE, 89, 90, 0, "Your agility is too low."},
            {"templar, strength short", KIN_TEMPLAR | KIN_MALE, 90, 89, 0, "Your strength is too low."},
            {"harakim man", KIN_HARAKIM | KIN_MALE, 90, 90, CT_ARCHHARAKIM_M, "become an Archharakim."},
            {"harakim woman", KIN_HARAKIM | KIN_FEMALE, 90, 90, CT_ARCHHARAKIM_F, "become an Archharakim."},
            {"harakim, willpower short", KIN_HARAKIM | KIN_MALE, 89, 90, 0, "Your willpower is too low."},
            {"harakim, intuition short", KIN_HARAKIM | KIN_MALE, 90, 89, 0, "Your intuition is too low."},
            {"mercenary", KIN_MERCENARY | KIN_MALE, 90, 90, 0, "You are neither Templar nor Harakim."},
    };

    for (const Row &r : rows) {
        BlankWorld w;

        define_classes();
        Worshipper v({.kindred = r.kindred});
        Item it = shrine_item(IDR_SHRINEOFCHANGE);
        const bool harakim = (r.kindred & KIN_HARAKIM) != 0;

        INFO(std::string(r.who));
        v.c->attrib[harakim ? AT_WILL : AT_AGIL][ST_BARE] = (unsigned char)r.a0;
        v.c->attrib[harakim ? AT_INT : AT_STREN][ST_BARE] = (unsigned char)r.a1;
        const Item drink = potion(v.c, IT_LIFEPOTION);

        CHECK(use(v.c, it) == 0);
        CHECK(has(v.heard(), r.words));
        if (r.want_temp) {
            CHECK(v.c->temp == r.want_temp);
        } else {
            CHECK(v.c->temp == FIXTURE_CHAR_TEMPLATE);
        }
        CHECK(v.c.hand().holds(drink) == !r.want_temp); /* the change uses it up */
        CHECK(drink->used == (r.want_temp ? USE_EMPTY : USE_ACTIVE));
    }
}

TEST_CASE("the shrine of change: the new class brings its limits, looks and skills; what one had of a skill is kept")
{
    BlankWorld w;

    define_classes();
    struct character &arch = game().world.char_templates[CT_ARCHTEMPLAR_M];
    for (int part : {ST_PRESET, ST_MAX, ST_DIFFICULTY}) {
        arch.hp[part] = (unsigned short)(100 + part);
        arch.end[part] = (unsigned short)(110 + part);
        arch.mana[part] = (unsigned short)(120 + part);
        arch.attrib[AT_BRAVE][part] = (unsigned char)(130 + part);
    }
    arch.kindred = KIN_ARCHTEMPLAR | KIN_MALE;
    arch.sprite = 777;
    arch.weapon_bonus = 3;
    arch.armor_bonus = 4;
    arch.gethit_bonus = 5;
    arch.skill[SK_REST][ST_BARE] = arch.skill[SK_REGEN][ST_BARE] = 1;
    arch.skill[SK_REST][ST_MAX] = 90;
    arch.skill[SK_REST][ST_PRESET] = 2;
    arch.skill[SK_REST][ST_DIFFICULTY] = 7;

    Worshipper v({.kindred = KIN_TEMPLAR | KIN_MALE | KIN_PURPLE});
    v.c->attrib[AT_AGIL][ST_BARE] = v.c->attrib[AT_STREN][ST_BARE] = 90;
    v.c->skill[SK_REST][ST_BARE] = 0;
    v.c->skill[SK_REGEN][ST_BARE] = 33;
    const int brave = v.c->attrib[AT_BRAVE][ST_BARE], hp = v.c->hp[ST_BARE];
    potion(v.c, IT_LIFEPOTION);
    use(v.c, shrine_item(IDR_SHRINEOFCHANGE));
    REQUIRE(v.c->temp == CT_ARCHTEMPLAR_M);
    for (int part : {ST_PRESET, ST_MAX, ST_DIFFICULTY}) {
        INFO("part ", part);
        CHECK(v.c->hp[part] == 100 + part);
        CHECK(v.c->end[part] == 110 + part);
        CHECK(v.c->mana[part] == 120 + part);
        CHECK(v.c->attrib[AT_BRAVE][part] == 130 + part);
    }
    CHECK(v.c->attrib[AT_BRAVE][ST_BARE] == brave);
    CHECK(v.c->hp[ST_BARE] == hp);
    CHECK(v.c->sprite == 777);
    CHECK(v.c->weapon_bonus == 3);
    CHECK(v.c->armor_bonus == 4);
    CHECK(v.c->gethit_bonus == 5);
    CHECK(v.c->kindred == (KIN_ARCHTEMPLAR | KIN_MALE | KIN_PURPLE)); /* the new class, and still of the Purple One */
    CHECK(v.c->skill[SK_REST][ST_DIFFICULTY] == 7);
    CHECK(v.c->skill[SK_REST][ST_BARE] == 1); /* a skill he lacked */
    CHECK(v.c->skill[SK_REST][ST_MAX] == 90);
    CHECK(v.c->skill[SK_REST][ST_PRESET] == 2);
    CHECK(v.c->skill[SK_REGEN][ST_BARE] == 33);

    /* one who is not the Purple One's does not become his */
    Worshipper u({.name = "Una", .kindred = KIN_TEMPLAR | KIN_MALE, .x = ARENA_X + 5});
    u.c->attrib[AT_AGIL][ST_BARE] = u.c->attrib[AT_STREN][ST_BARE] = 90;
    potion(u.c, IT_LIFEPOTION);
    use(u.c, shrine_item(IDR_SHRINEOFCHANGE));
    REQUIRE(u.c->temp == CT_ARCHTEMPLAR_M);
    CHECK(u.c->kindred == (KIN_ARCHTEMPLAR | KIN_MALE));
}

TEST_CASE("the shrine of change: a greater potion makes a mercenary a warrior or a sorcerer at 60, and others are "
          "refused")
{
    struct Row {
        const char *who;
        unsigned int kindred;
        int temp; /* the potion */
        int a0, a1;
        int want_temp;
        const char *words;
    };
    const Row rows[] = {
            {"heal 1", KIN_MERCENARY | KIN_MALE, IT_GREATERHEAL, 60, 60, CT_WARRIOR_M, "become a Warrior."},
            {"heal 2", KIN_MERCENARY | KIN_FEMALE, IT_GREATERHEAL2, 60, 60, CT_WARRIOR_F, "become a Warrior."},
            {"heal, short", KIN_MERCENARY | KIN_MALE, IT_GREATERHEAL, 59, 60, 0, "Your agility is too low."},
            {"mana 1", KIN_MERCENARY | KIN_MALE, IT_GREATERMANA, 60, 60, CT_SORCERER_M, "become a Sorcerer."},
            {"mana 2", KIN_MERCENARY | KIN_FEMALE, IT_GREATERMANA2, 60, 60, CT_SORCERER_F, "become a Sorcerer."},
            {"mana, short", KIN_MERCENARY | KIN_MALE, IT_GREATERMANA, 60, 59, 0, "Your intuition is too low."},
            {"heal, templar", KIN_TEMPLAR | KIN_MALE, IT_GREATERHEAL, 60, 60, 0, "You are not a Mercenary."},
            {"mana, harakim", KIN_HARAKIM | KIN_MALE, IT_GREATERMANA, 60, 60, 0, "You are not a Mercenary."},
    };

    for (const Row &r : rows) {
        BlankWorld w;

        define_classes();
        Worshipper v({.kindred = r.kindred});
        Item it = shrine_item(IDR_SHRINEOFCHANGE);
        const bool mana = r.temp == IT_GREATERMANA || r.temp == IT_GREATERMANA2;

        INFO(std::string(r.who));
        v.c->attrib[mana ? AT_WILL : AT_AGIL][ST_BARE] = (unsigned char)r.a0;
        v.c->attrib[mana ? AT_INT : AT_STREN][ST_BARE] = (unsigned char)r.a1;
        const Item drink = potion(v.c, r.temp);

        CHECK(use(v.c, it) == 0);
        CHECK(has(v.heard(), r.words));
        if (r.want_temp) {
            CHECK(v.c->temp == r.want_temp);
        } else {
            CHECK(v.c->temp == FIXTURE_CHAR_TEMPLATE);
        }
        CHECK(v.c.hand().holds(drink) == !r.want_temp); /* the change uses it up */
        CHECK(drink->used == (r.want_temp ? USE_EMPTY : USE_ACTIVE));
    }
}

/* ---- the Seyan'Du shrines ---- */

namespace {

Worshipper seyan(int luck = 100)
{
    Worshipper v({.name = "Seyan", .kindred = KIN_SEYAN_DU | KIN_MALE});

    v.c->luck = luck;
    return v;
}

} // namespace

TEST_CASE("Seyan'Du shrines: only a Seyan'Du is welcome")
{
    BlankWorld w;
    Worshipper v;
    Item it = shrine_item(IDR_SEYANSHRINE);

    SeyanShrineData(it).set_bit(1);
    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "You have the feeling you're in the wrong place here."));
    CHECK(v.c->player.seyan_shrines == 0u);
}

TEST_CASE("Seyan'Du shrines: one without a sword is given one for fifty luck, or refused when poor")
{
    BlankWorld w;

    define_item_template(IT_SEYANSWORD, {.name = "Seyan sword", .flags = IF_TAKE, .driver = IDR_SEYANSWORD});
    define_item_template(IT_SEYANSWORD_VOID, {.name = "void sword", .flags = IF_TAKE});
    Worshipper v = seyan(49);
    Item it = shrine_item(IDR_SEYANSHRINE);

    SeyanShrineData(it).set_bit(1);
    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "deemed you unworthy to receive a new blade"));
    CHECK(v.c->luck == 49);
    CHECK(v.c->player.seyan_shrines == 0u);

    v.c->luck = 50;
    use(v.c, it);
    CHECK(has(v.heard(), "deemed you worthy to receive a new blade"));
    CHECK(v.c->luck == 10); /* 50 spent, 10 for the new shrine */
    bool found = false;

    for (auto [slot, item] : v.c.inventory()) {
        if (item->driver == IDR_SEYANSWORD) {
            found = true;
            CHECK(SeyanSwordData(item).owner() == (unsigned)v.c.nr());
        }
    }
    CHECK(found);
}

TEST_CASE("Seyan'Du shrines: the new blade is made strong and bears his name, not what he has in his hand meanwhile")
{
    for (bool armed : {false, true}) {
        INFO("armed ", armed);
        BlankWorld w;
        define_item_template(IT_SEYANSWORD, {.name = "Seyan sword", .flags = IF_TAKE, .driver = IDR_SEYANSWORD});
        Worshipper v = seyan(100);
        Item it = shrine_item(IDR_SEYANSHRINE);
        const int empty_record = Item(0)->weapon[0];
        Item stick;

        if (armed) {
            stick = carry_item(v.c, Carried::worn, WN_RHAND, {.name = "stick"});
            stick->weapon[0] = 3;
            stick->temp = IT_FLASK;
        }
        SeyanShrineData(it).set_bit(1);
        use(v.c, it);

        const Item blade((int)v.c->item[0]);
        REQUIRE(blade);
        CHECK(blade->weapon[0] == 15 + 1 * 4);
        CHECK(blade->temp == 0);
        CHECK(std::string(blade->description).find("It bears the name Seyan.") != std::string::npos);
        CHECK(Item(0)->weapon[0] == empty_record);
        if (armed) {
            CHECK(stick->weapon[0] == 3);
            CHECK(stick->temp == IT_FLASK);
            CHECK(std::string(stick->description).find("Seyan") == std::string::npos);
        }
    }
}

TEST_CASE("Seyan'Du shrines: a new shrine is counted once, gives luck once and strengthens the sword by the shrines "
          "found")
{
    BlankWorld w;

    define_item_template(IT_SEYANSWORD, {.name = "Seyan sword", .flags = IF_TAKE, .driver = IDR_SEYANSWORD});
    Worshipper v = seyan(0);
    Item sword = carry_item(v.c, Carried::worn, WN_RHAND, {.name = "sword", .driver = IDR_SEYANSWORD});
    Item first = shrine_item(IDR_SEYANSHRINE);
    Item second = shrine_item(IDR_SEYANSHRINE);
    Item third = shrine_item(IDR_SEYANSHRINE);

    SeyanSwordData(sword).set_owner(v.c.nr());
    SeyanShrineData(first).set_bit(1);
    SeyanShrineData(second).set_bit(2);
    SeyanShrineData(third).set_bit(4);
    sword->temp = IT_SEYANSWORD;
    sword->flags &= ~IF_UPDATE;
    use(v.c, first);
    CHECK(has(v.heard(), "You found a new shrine of Kwai!"));
    CHECK(v.c->luck == 10);
    CHECK(sword->weapon[0] == 15 + 1 * 4);
    CHECK(sword->temp == 0);
    CHECK(std::string(sword->description) ==
          "A huge, two-handed sword, engraved with runes and magic symbols. It bears the name Seyan.");

    CHECK(sword.has(IF_UPDATE)); /* the player sees it */

    use(v.c, first); /* the same shrine: nothing new */
    CHECK(has(v.heard(), "You have visited 1 of the 3 shrines of Kwai."));
    CHECK(v.c->luck == 10);
    use(v.c, second);
    use(v.c, third);
    CHECK(has(v.heard(), "You have visited 3 of the 3 shrines of Kwai."));
    CHECK(sword->weapon[0] == 15 + 3 * 4);
    CHECK(v.c->player.seyan_shrines == 7u);
}

TEST_CASE("Seyan'Du shrines: swords of his that are not the one he wields are voided before a new one is made")
{
    BlankWorld w;

    define_item_template(IT_SEYANSWORD, {.name = "Seyan sword", .flags = IF_TAKE, .driver = IDR_SEYANSWORD});
    define_item_template(IT_SEYANSWORD_VOID, {.name = "void sword", .flags = IF_TAKE});
    Worshipper v = seyan(100);
    Item it = shrine_item(IDR_SEYANSHRINE);
    Item lost = make_item({.name = "lost sword", .driver = IDR_SEYANSWORD, .x = 20, .y = 20});
    Item alien = make_item({.name = "alien sword", .driver = IDR_SEYANSWORD, .x = 21, .y = 21});

    SeyanShrineData(it).set_bit(1);
    SeyanSwordData(lost).set_owner(v.c.nr());
    SeyanSwordData(alien).set_owner(v.c.nr() + 1);
    use(v.c, it);
    CHECK(lost->temp == IT_SEYANSWORD_VOID);
    CHECK(lost->x == 20);
    CHECK(alien->temp != IT_SEYANSWORD_VOID);
}

/* ---- the shrines of the eighth labyrinth part ---- */

TEST_CASE("lab 8 shrines: only the offered item is taken, and the gift comes in the pack or else the hand")
{
    BlankWorld w;
    Worshipper v;
    const int offer = FIXTURE_ITEM_TEMPLATE - 1, gift = FIXTURE_ITEM_TEMPLATE - 2;
    Item it = shrine_item(IDR_LAB8SHRINE);

    define_item_template(offer, {.name = "offering", .flags = IF_TAKE});
    define_item_template(gift, {.name = "gift", .flags = IF_TAKE});
    Lab8ShrineData(it).set_offer(offer);
    Lab8ShrineData(it).set_gift(gift);

    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "it would be apropriate to give the Goddess a present"));

    Item wrong = carry_item(v.c, Carried::hand, 0, {.name = "wrong"});

    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "The Goddess only wants her property back, and rejects your offer."));
    CHECK(wrong->used == USE_ACTIVE);

    v.c.hand().clear();
    v.c.hand().hold_money(100);
    CHECK(use(v.c, it) == 0); /* money is not the offered item either */
    CHECK(has(v.heard(), "rejects your offer"));
    v.c.hand().clear();

    Item right = Item::create(offer);

    right->carried = (unsigned)v.c.nr();
    v.c.hand().hold(right);
    CHECK(use(v.c, it) == 1);
    CHECK(right->used == USE_EMPTY);
    CHECK(has(v.heard(), "The Goddess has given you a gift in return!"));
    bool in_pack = false;

    for (auto [slot, item] : v.c.inventory()) {
        in_pack = in_pack || item->temp == gift;
    }
    CHECK(in_pack);
}

TEST_CASE("lab 8 shrines: with a full pack the gift is put in the hand")
{
    BlankWorld w;
    Worshipper v;
    const int offer = FIXTURE_ITEM_TEMPLATE - 1, gift = FIXTURE_ITEM_TEMPLATE - 2;
    Item it = shrine_item(IDR_LAB8SHRINE);

    define_item_template(offer, {.name = "offering", .flags = IF_TAKE});
    define_item_template(gift, {.name = "gift", .flags = IF_TAKE});
    Lab8ShrineData(it).set_offer(offer);
    Lab8ShrineData(it).set_gift(gift);
    for (int n = 0; n < MAXINV; n++) {
        carry_item(v.c, Carried::pack, n, {.name = "filler"});
    }
    Item right = Item::create(offer);

    right->carried = (unsigned)v.c.nr();
    v.c.hand().hold(right);
    CHECK(use(v.c, it) == 1);
    REQUIRE(v.c.hand().item());
    CHECK(v.c.hand().item()->temp == gift);
}

TEST_CASE("lab 8 money shrines: coins of enough worth move the giver, and refill his mana when it was short")
{
    BlankWorld w;
    Worshipper v;
    Item it = shrine_item(IDR_LAB8MONEYSHRINE);

    MoneyShrineData(it).set_price(500);
    MoneyShrineData(it).set_x(FAR_PLACE_X);
    MoneyShrineData(it).set_y(FAR_PLACE_Y);

    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "it would be apropriate to give the Goddess a present"));

    carry_item(v.c, Carried::hand, 0, {.name = "thing"});
    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "Only money is accepted at this shrine."));
    v.c.hand().clear();

    v.c.hand().hold_money(499);
    CHECK(use(v.c, it) == 0);
    CHECK(has(v.heard(), "Your offering is not sufficient, and was rejected."));
    CHECK(v.c.hand().holds_money());
    CHECK(v.c->x == ARENA_X);

    v.c->a_mana = 0;
    v.c.hand().hold_money(500);
    CHECK(use(v.c, it) == 1);
    CHECK(v.c.hand().empty());
    CHECK(v.c->x == FAR_PLACE_X);
    CHECK(v.c->y == FAR_PLACE_Y);
    CHECK(v.c->a_mana == v.c->mana[ST_TOTAL] * 1000);
    CHECK(has(v.heard(), "Goddess of Magic"));

    /* with full mana there is no message about it */
    v.c.hand().hold_money(900);
    CHECK(use(v.c, it) == 1);
    CHECK_FALSE(has(v.heard(), "Goddess of Magic"));
}

/* ---- the staff of kill undead ---- */

TEST_CASE("the staff of kill undead: it works only in the right hand, hurts the undead near and not the living")
{
    BlankWorld w;
    Worshipper v;
    Item staff = carry_item(v.c, Carried::pack, 0, {.name = "staff", .driver = IDR_KILLUNDEAD});
    Character near_undead = make_npc({.name = "Zombie", .flags = CF_UNDEAD, .hp = 5000, .x = ARENA_X + 4});
    Character far_undead = make_npc({.name = "Far zombie", .flags = CF_UNDEAD, .hp = 5000, .x = ARENA_X + 9});
    Character living = make_npc({.name = "Rat", .hp = 5000, .x = ARENA_X, .y = ARENA_Y + 3});

    near_undead->a_hp = far_undead->a_hp = living->a_hp = 5000 * 1000;
    CHECK(use(v.c, staff) == 0); /* not wielded */
    CHECK(near_undead->a_hp == 5000 * 1000);

    v.c->item[0] = 0;
    v.c->worn[WN_RHAND] = (unsigned)staff.nr();
    staff->carried = (unsigned)v.c.nr();
    CHECK(use(v.c, staff) == 1);
    CHECK(near_undead->a_hp < 5000 * 1000);
    CHECK(pictures(near_undead) == std::vector<int>{SPELL_VISUAL_UNDEAD_HIT});
    CHECK(pictures(v.c) == std::vector<int>{SPELL_VISUAL_UNDEAD_CAST});
    CHECK(pictures(far_undead).empty());
    CHECK(far_undead->a_hp == 5000 * 1000);
    CHECK(living->a_hp == 5000 * 1000);
}

TEST_CASE("the staff of kill undead: an undead that dies of it is left as a body")
{
    BlankWorld w;
    Worshipper v;
    Item staff = carry_item(v.c, Carried::worn, WN_RHAND, {.name = "staff", .driver = IDR_KILLUNDEAD});
    Character weak = make_npc({.name = "Ghoul", .flags = CF_UNDEAD, .hp = 5, .x = ARENA_X + 2});
    weak->a_hp = 1000;
    use(v.c, staff);
    CHECK(weak.is_body());
    CHECK(pictures_at(ARENA_X + 2, ARENA_Y) == std::vector<int>{SPELL_VISUAL_UNDEAD_KILL});
}

TEST_CASE("shrines: the gods' stance changes exactly at ten thousand below, zero, a hundred and a thousand")
{
    struct Row {
        int luck_after;
        const char *words;
    };
    const Row rows[] = {
            {-10001, "the gods are mad at you"},
            {-10000, "the gods are angry at you"},
            {-1, "the gods are angry at you"},
            {0, "the gods stance towards you is neutral"},
            {99, "the gods stance towards you is neutral"},
            {100, "the gods are pleased with you"},
            {999, "the gods are pleased with you"},
            {1000, "the gods are very fond of you"},
    };

    for (const Row &r : rows) {
        BlankWorld w;
        Worshipper v;
        Item it = shrine_item(IDR_SHRINE);

        v.c->points_tot = 1000000;
        v.c->luck = r.luck_after + 2; /* an insulting offering costs two */
        v.c.hand().hold_money(1);
        use(v.c, it);
        INFO(r.luck_after);
        CHECK(v.c->luck == r.luck_after);
        CHECK(has(v.heard(), r.words));
    }
}

TEST_CASE("the staff of kill undead: it reaches eight tiles left and up, and seven right and down")
{
    struct Row {
        int dx, dy;
        bool hit;
    };
    const Row rows[] = {{-8, 0, true}, {7, 0, true}, {8, 0, false}, {-9, 0, false},
                        {0, -8, true}, {0, 7, true}, {0, 8, false}, {0, -9, false}};

    for (const Row &r : rows) {
        BlankWorld w;
        Worshipper v;
        Item staff = carry_item(v.c, Carried::worn, WN_RHAND, {.name = "staff", .driver = IDR_KILLUNDEAD});
        Character undead =
                make_npc({.name = "Zombie", .flags = CF_UNDEAD, .hp = 5000, .x = ARENA_X + r.dx, .y = ARENA_Y + r.dy});

        undead->a_hp = 5000 * 1000;
        INFO(r.dx);
        INFO(r.dy);
        CHECK(use(v.c, staff) == 1);
        CHECK((undead->a_hp < 5000 * 1000) == r.hit);
    }
}

TEST_CASE("the staff of kill undead: the staff itself wears down by five hundred")
{
    BlankWorld w;
    Worshipper v;
    Item staff = carry_item(v.c, Carried::worn, WN_RHAND, {.name = "staff", .driver = IDR_KILLUNDEAD});

    staff->max_damage = 100000;
    use(v.c, staff);
    CHECK(staff->current_damage == 500u);
}
