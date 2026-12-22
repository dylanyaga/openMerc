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
 * The raising scrolls, the spell scrolls and the gods' weapons
 * (items/kinds/magic.cpp), each by what it does to its reader, on a blank
 * world.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "game/items/kinds/kinds.h"

#include "fixture.h"

namespace {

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

struct Reader {
    Listener ear{MAXPLAYER - 1};
    Character c;

    explicit Reader(const CharSpec &spec = {}) : c(make_player(spec))
    {
        ear.attach(c.nr());
        told(ear);
    }
    std::string heard()
    {
        return all_told(ear);
    }
};

int use(Character c, Item it)
{
    return item_kind(it->driver).use(c, it);
}

Item scroll(Reader &r, int driver, int slot = 0)
{
    return carry_item(r.c, Carried::pack, slot,
                      {.name = "scroll", .flags = IF_TAKE | IF_USE | IF_USESPECIAL | IF_LOOKSPECIAL, .driver = driver});
}

} // namespace

TEST_CASE("skill scrolls: one that teaches a skill the reader lacks gives it at one, and is used up")
{
    BlankWorld w;
    Reader r;
    Item s = scroll(r, IDR_SKILLSCROLL);

    ScrollData(s).set_skill(SK_HEAL);
    r.c->skill[SK_HEAL][ST_MAX] = 50;
    r.c->skill[SK_HEAL][ST_BARE] = 0;
    CHECK(use(r.c, s) == 1);
    CHECK(r.c->skill[SK_HEAL][ST_BARE] == 1);
    CHECK(s->used == USE_EMPTY);
    CHECK(r.c->item[0] == 0);
    CHECK(has(r.heard(), "You learned Heal!"));
}

TEST_CASE("skill scrolls: a skill the reader can never learn is refused and the scroll kept")
{
    BlankWorld w;
    Reader r;
    Item s = scroll(r, IDR_SKILLSCROLL);

    ScrollData(s).set_skill(SK_HEAL);
    r.c->skill[SK_HEAL][ST_MAX] = 0;
    r.c->skill[SK_HEAL][ST_BARE] = 0;
    CHECK(use(r.c, s) == 0);
    CHECK(s->used == USE_ACTIVE);
    CHECK(r.c->item[0] == (unsigned)s.nr());
    CHECK(has(r.heard(), "This scroll teaches Heal, which you cannot learn."));
}

TEST_CASE(
        "skill scrolls: a known skill rises by one for the experience it costs, unless it is at its top or only taught")
{
    BlankWorld w;
    Reader r;
    Item s = scroll(r, IDR_SKILLSCROLL);

    ScrollData(s).set_skill(SK_HEAL);
    r.c->skill[SK_HEAL][ST_MAX] = 50;
    r.c->skill[SK_HEAL][ST_BARE] = 10;
    const unsigned before = r.c->points_tot;

    CHECK(use(r.c, s) == 1);
    CHECK(r.c->skill[SK_HEAL][ST_BARE] == 11);
    CHECK(r.c->points_tot > before);
    CHECK(has(r.heard(), "Raised Heal by one."));

    Item top = scroll(r, IDR_SKILLSCROLL, 1);

    ScrollData(top).set_skill(SK_HEAL);
    r.c->skill[SK_HEAL][ST_MAX] = 11;
    CHECK(use(r.c, top) == 0);
    CHECK(r.c->skill[SK_HEAL][ST_BARE] == 11);
    CHECK(has(r.heard(), "You cannot raise Heal any higher."));

    Item only = scroll(r, IDR_SKILLSCROLL, 2);

    ScrollData(only).set_skill(SK_HEAL);
    ScrollData(only).set_newonly(1);
    r.c->skill[SK_HEAL][ST_MAX] = 50;
    CHECK(use(r.c, only) == 0);
    CHECK(has(r.heard(), "You already know Heal."));
    CHECK(only->used == USE_ACTIVE);
}

TEST_CASE("attribute scrolls: an attribute rises by one for the experience it costs, unless it is at its top")
{
    BlankWorld w;
    Reader r;
    Item s = scroll(r, IDR_ATTRIBSCROLL);

    ScrollData(s).set_attrib(AT_STREN);
    r.c->attrib[AT_STREN][ST_MAX] = 60;
    r.c->attrib[AT_STREN][ST_DIFFICULTY] = 3;
    r.c->attrib[AT_STREN][ST_BARE] = 20;
    const unsigned before = r.c->points_tot;

    CHECK(use(r.c, s) == 1);
    CHECK(r.c->attrib[AT_STREN][ST_BARE] == 21);
    CHECK(r.c->points_tot > before);
    CHECK(s->used == USE_EMPTY);
    CHECK(has(r.heard(), "Raised Strength by one."));

    Item top = scroll(r, IDR_ATTRIBSCROLL, 1);

    ScrollData(top).set_attrib(AT_STREN);
    r.c->attrib[AT_STREN][ST_MAX] = 21;
    CHECK(use(r.c, top) == 0);
    CHECK(top->used == USE_ACTIVE);
    CHECK(has(r.heard(), "You cannot raise Strength any higher."));
}

TEST_CASE("pool scrolls: hitpoints, endurance and mana rise by the scroll's amount, or the scroll says no at the top")
{
    struct Row {
        int driver;
        const char *name;
        int (*bare)(Character);
        void (*set)(Character, int, int);
    };
    const Row rows[] = {
            {IDR_HPSCROLL, "Hitpoints", [](Character c) { return (int)c->hp[ST_BARE]; },
             [](Character c, int bare, int max) {
                 c->hp[ST_BARE] = (unsigned short)bare;
                 c->hp[ST_MAX] = (unsigned short)max;
                 c->hp[ST_DIFFICULTY] = 3;
             }},
            {IDR_ENDSCROLL, "Endurance", [](Character c) { return (int)c->end[ST_BARE]; },
             [](Character c, int bare, int max) {
                 c->end[ST_BARE] = (unsigned short)bare;
                 c->end[ST_MAX] = (unsigned short)max;
                 c->end[ST_DIFFICULTY] = 3;
             }},
            {IDR_MANASCROLL, "Mana", [](Character c) { return (int)c->mana[ST_BARE]; },
             [](Character c, int bare, int max) {
                 c->mana[ST_BARE] = (unsigned short)bare;
                 c->mana[ST_MAX] = (unsigned short)max;
                 c->mana[ST_DIFFICULTY] = 3;
             }},
    };

    for (const Row &row : rows) {
        BlankWorld w;
        Reader r;
        Item s = scroll(r, row.driver);

        INFO(std::string(row.name));
        ScrollData(s).set_amount(5);
        row.set(r.c, 60, 200);
        const unsigned before = r.c->points_tot;

        CHECK(use(r.c, s) == 1);
        CHECK(row.bare(r.c) == 65);
        CHECK(r.c->points_tot > before);
        CHECK(s->used == USE_EMPTY);
        CHECK(has(r.heard(), (std::string("Raised ") + row.name + " by 5.").c_str()));

        Item again = scroll(r, row.driver, 1);

        ScrollData(again).set_amount(5);
        row.set(r.c, 200, 200);
        CHECK(use(r.c, again) == 0);
        CHECK(row.bare(r.c) == 200);
        CHECK(again->used == USE_ACTIVE);
        CHECK(has(r.heard(), (std::string("You cannot raise ") + row.name + " any higher.").c_str()));
    }
}

TEST_CASE("spell scrolls: a look says what is in it and how many charges are left (one charge: \"1 charges\", a quirk "
          "kept)")
{
    BlankWorld w;
    Reader r;
    Item s = scroll(r, IDR_SPELLSCROLL);

    copy_text(s->description, "A scroll of blessing.");
    SpellData(s).set_charges(3);
    s.describe_to(r.c);
    std::string text = r.heard();

    CHECK(has(text, "A scroll of blessing."));
    CHECK(has(text, "There are 3 charge left."));
    SpellData(s).set_charges(1);
    s.describe_to(r.c);
    CHECK(has(r.heard(), "There are 1 charges left."));
}

TEST_CASE("spell scrolls: an empty scroll does nothing; a charge is spent on a good spell, which halves the value")
{
    BlankWorld w;
    define_item_template(IT_BLANK, {.name = "blank", .flags = IF_TAKE});
    Reader r;
    Item s = scroll(r, IDR_SPELLSCROLL);

    SpellData(s).set_spell(SK_BLESS);
    SpellData(s).set_power(20);
    SpellData(s).set_charges(0);
    CHECK(use(r.c, s) == 0);
    CHECK(has(r.heard(), "Nothing happened!"));

    s->value = 1000;
    SpellData(s).set_charges(2);
    CHECK(use(r.c, s) == 0); /* one charge left: not used up */
    CHECK(SpellData(s).charges() == 1u);
    CHECK(s->value == 500u);
    bool blessed = false;

    for (auto [slot, it] : r.c.spells()) {
        blessed = blessed || it->temp == SK_BLESS;
    }
    CHECK(blessed);

    CHECK(use(r.c, s) == 1); /* the last charge: the scroll is used up */
    CHECK(SpellData(s).charges() == 0u);
    CHECK(s->value == 250u);
}

TEST_CASE("spell scrolls: a good spell aimed at a monster is turned on the reader, one aimed at somebody unseen is "
          "refused")
{
    BlankWorld w;
    define_item_template(IT_BLANK, {.name = "blank", .flags = IF_TAKE});
    Reader r;
    Character other = make_player({.name = "Other", .x = ARENA_X + 3});
    Character far = make_player({.name = "Far", .x = ARENA_X + 90});
    Character monster = make_npc({.name = "Rat", .x = ARENA_X + 2});
    Item s = scroll(r, IDR_SPELLSCROLL);

    SpellData(s).set_spell(SK_BLESS);
    SpellData(s).set_power(20);
    SpellData(s).set_charges(5);

    r.c->skill_target1 = (unsigned short)monster.nr();
    use(r.c, s);
    CHECK(has(r.heard(), "Changed target of spell from Rat to Tester."));

    r.c->skill_target1 = (unsigned short)far.nr();
    CHECK(use(r.c, s) == 0);
    CHECK(has(r.heard(), "You cannot see your target."));
    CHECK(SpellData(s).charges() == 4u);

    r.c->skill_target1 = (unsigned short)other.nr();
    use(r.c, s);
    CHECK(SpellData(s).charges() == 3u);
    CHECK_FALSE(has(r.heard(), "Changed target"));
}

TEST_CASE("spell scrolls: a hostile spell needs a target one may attack")
{
    BlankWorld w;
    define_item_template(IT_BLANK, {.name = "blank", .flags = IF_TAKE});
    Reader r;
    Character friendly = make_player({.name = "Friend", .x = ARENA_X + 3});
    Character monster = make_npc({.name = "Rat", .x = ARENA_X + 2});
    Item s = scroll(r, IDR_SPELLSCROLL);

    monster->any.group = 9;
    SpellData(s).set_spell(SK_CURSE);
    SpellData(s).set_power(20);
    SpellData(s).set_charges(5);

    r.c->skill_target1 = (unsigned short)friendly.nr();
    CHECK(use(r.c, s) == 0);
    CHECK(SpellData(s).charges() == 5u);

    r.c->skill_target1 = (unsigned short)monster.nr();
    use(r.c, s);
    CHECK(SpellData(s).charges() == 4u);
}

TEST_CASE("the gods' weapons: they only work wielded in the right hand")
{
    for (int driver : {(int)IDR_SKUAWEAPON, (int)IDR_PURPLEWEAPON}) {
        BlankWorld w;
        Reader r;
        Item weapon = carry_item(r.c, Carried::pack, 0, {.name = "weapon", .driver = driver});

        INFO(driver);
        CHECK(use(r.c, weapon) == 0);
        CHECK(has(r.heard(), "if you're not wielding it."));
        CHECK(weapon->used == USE_ACTIVE);
    }
}

TEST_CASE("the gods' weapons: a follower of the god is protected and given a common weapon, another loses the weapon")
{
    struct Row {
        const char *what;
        int driver;
        unsigned int kindred;
        bool serves;
        const char *words;
    };
    const Row rows[] = {
            {"Skua's weapon in a mercenary's hand", IDR_SKUAWEAPON, KIN_MERCENARY | KIN_MALE, true,
             "You feel Skua's presence protect you."},
            {"Skua's weapon in a purple one's hand", IDR_SKUAWEAPON, KIN_MERCENARY | KIN_MALE | KIN_PURPLE, false,
             "How dare you to call on Skua to help you? Slave of the Purple One!"},
            {"the Purple One's weapon in a purple one's hand", IDR_PURPLEWEAPON, KIN_MERCENARY | KIN_MALE | KIN_PURPLE,
             true, "You feel the Purple One's presence protect you."},
            {"the Purple One's weapon in a mercenary's hand", IDR_PURPLEWEAPON, KIN_MERCENARY | KIN_MALE, false,
             "How dare you to call on the Purple One to help you? Slave of Skua!"},
    };

    for (const Row &row : rows) {
        BlankWorld w;
        const int common = FIXTURE_ITEM_TEMPLATE - 1;

        define_item_template(common, {.name = "common sword", .flags = IF_TAKE});
        Reader r({.kindred = row.kindred});
        Item weapon = carry_item(r.c, Carried::worn, WN_RHAND, {.name = "god weapon", .driver = row.driver});

        INFO(std::string(row.what));
        WeaponData(weapon).set_replace(common);
        CHECK(use(r.c, weapon) == 1);
        CHECK(weapon->used == USE_EMPTY);
        const std::string text = r.heard();

        CHECK(has(text, row.words));
        if (row.serves) {
            CHECK(has(text, "He takes away His weapon and replaces it by a common one."));
            REQUIRE(r.c->worn[WN_RHAND] != 0u);
            CHECK(Item(r.c->worn[WN_RHAND])->temp == common);
            CHECK(Item(r.c->worn[WN_RHAND])->carried == (unsigned)r.c.nr());
        } else {
            CHECK(has(text, "Your weapon vanished."));
            CHECK(r.c->worn[WN_RHAND] == 0u);
        }
    }
}

TEST_CASE("the stone with the sword: only a strong enough hand may draw it, and only while it is not in use")
{
    BlankWorld w;
    Reader r({.attrib = 100});
    const int sword = FIXTURE_ITEM_TEMPLATE - 1;

    define_item_template(sword, {.name = "stone sword", .flags = IF_TAKE});
    Item stone =
            make_item({.name = "stone", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_STONESWORD, .x = 20, .y = 20});

    stone->data[IDD_STONESWORD_TEMPLATE] = (unsigned)sword;
    stone->active = 1;
    CHECK(use(r.c, stone) == 0);
    stone->active = 0;
    stone->data[IDD_STONESWORD_TEMPLATE] = 0;
    CHECK(use(r.c, stone) == 0);
    stone->data[IDD_STONESWORD_TEMPLATE] = (unsigned)sword;
    r.c->attrib[AT_STREN][ST_TOTAL] = 99;
    CHECK(use(r.c, stone) == 0);
    CHECK(has(r.heard(), "You're not strong enough."));
    r.c->attrib[AT_STREN][ST_TOTAL] = 100;
    CHECK(use(r.c, stone) == 1);
    CHECK(has(r.heard(), "You got a stone sword."));
    bool drawn = false;

    for (auto [slot, it] : r.c.inventory()) {
        drawn = drawn || it->temp == sword;
    }
    CHECK(drawn);
}

TEST_CASE("soulstones: used on their own they only say how they are used")
{
    BlankWorld w;
    Reader r;
    Item stone = scroll(r, IDR_SOULSTONE);

    CHECK(use(r.c, stone) == 0);
    CHECK(has(r.heard(), "Try using something with the soulstone."));
    r.c.hand().hold_money(5);
    CHECK(use(r.c, stone) == 0);
    CHECK(has(r.heard(), "Try using something with the soulstone."));
}

TEST_CASE("raising scrolls: the experience a raise costs is added, exactly what the raise costs")
{
    BlankWorld w;
    Reader r;

    r.c->skill[SK_HEAL][ST_MAX] = 50;
    r.c->skill[SK_HEAL][ST_BARE] = 10;
    r.c->skill[SK_HEAL][ST_DIFFICULTY] = 3;
    r.c->attrib[AT_STREN][ST_MAX] = 60;
    r.c->attrib[AT_STREN][ST_BARE] = 20;
    r.c->attrib[AT_STREN][ST_DIFFICULTY] = 3;
    r.c->hp[ST_MAX] = 200;
    r.c->hp[ST_BARE] = 60;
    r.c->hp[ST_DIFFICULTY] = 3;
    r.c->points_tot = 100000;
    Item a = scroll(r, IDR_SKILLSCROLL, 0);
    Item b = scroll(r, IDR_ATTRIBSCROLL, 1);
    Item c = scroll(r, IDR_HPSCROLL, 2);

    ScrollData(a).set_skill(SK_HEAL);
    ScrollData(b).set_attrib(AT_STREN);
    ScrollData(c).set_amount(3);
    unsigned before = r.c->points_tot;

    use(r.c, a);
    CHECK(r.c->points_tot - before == (unsigned)RaiseCost::skill(10, 3));
    before = r.c->points_tot;
    use(r.c, b);
    CHECK(r.c->points_tot - before == (unsigned)RaiseCost::attrib(20, 3));
    before = r.c->points_tot;
    use(r.c, c);
    CHECK(r.c->points_tot - before == (unsigned)(RaiseCost::hp(60, 3) + RaiseCost::hp(61, 3) + RaiseCost::hp(62, 3)));
}
