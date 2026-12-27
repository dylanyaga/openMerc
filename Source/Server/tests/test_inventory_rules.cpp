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
 * Items in hand and on the body (game/characters/inventory.cpp, shop.cpp,
 * depot.cpp, look.cpp): giving what is held, storing it, wearing it and the
 * wearing requirements, sorting the backpack, shops and looting bodies, the
 * bank and the depot, and looking at items and characters. Every case builds
 * what it needs on a blank world.
 */
#include "testutil.h"

#include <string.h>

#include <map>
#include <optional>
#include <string>

#include "core/server.h"
#include "app/game.h"
#include "app/app.h"
#include "game/characters/character_rules.h"
#include "game/characters/depot.h"
#include "game/characters/shop.h"
#include "game/characters/do.h"
#include "game/items/item_data.h"
#include "game/npc/driver.h"
#include "core/helper.h"

#include "fixture.h"
#include "client_player.h"

namespace {

/* a pair of characters standing next to each other: giver with a listener, taker with another */
struct Two {
    Character a, b;
    Listener la{MAXPLAYER - 1}, lb{MAXPLAYER - 2};

    Two(bool a_player = true, bool b_player = true, int row = 0)
    {
        CharSpec sa{.name = "Giver", .x = ARENA_X, .y = ARENA_Y + row},
                sb{.name = "Taker", .x = ARENA_X + 1, .y = ARENA_Y + row};

        a = a_player ? make_player(sa) : make_npc(sa);
        b = b_player ? make_player(sb) : make_npc(sb);
        if (a_player) {
            la.attach(a.nr());
        }
        if (b_player) {
            lb.attach(b.nr());
        }
    }
};

int backpack_count(Character c)
{
    int n = 0;

    for (int slot = 0; slot < MAXINV; slot++) {
        n += c->item[slot] != 0;
    }
    return n;
}

} // namespace

TEST_CASE("giving: with nothing in the hand it fails and says nothing")
{
    BlankWorld w;
    Two t;

    t.a->cerrno = ERR_SUCCESS;
    t.a.give_held_to(t.b);
    CHECK(t.a->cerrno == ERR_FAILED);
    CHECK(told(t.la).empty());
    CHECK(told(t.lb).empty());
}

TEST_CASE("giving: money moves to the taker, both are told in gold and silver, the hand is empty")
{
    BlankWorld w;
    Two t;

    t.b->gold = 50;
    t.a.hand().hold_money(12345);
    t.a.give_held_to(t.b);
    CHECK(t.a->cerrno == ERR_SUCCESS);
    CHECK(t.b->gold == 12395);
    CHECK(t.a.hand().empty());
    CHECK(has(all_told(t.la), "You give the gold to Taker."));
    CHECK(has(all_told(t.lb), "You got 123G 45S from Giver."));
}

TEST_CASE("giving: a lag scroll cannot be given, and the giver is told so and stops giving")
{
    BlankWorld w;
    Two t;
    Item scroll = carry_item(t.a, Carried::hand);

    scroll->temp = IT_LAGSCROLL;
    t.a->misc_action = DR_GIVE;
    t.a.give_held_to(t.b);
    CHECK(has(all_told(t.la), "You're not allowed to do that!"));
    CHECK(t.a->misc_action == DR_IDLE);
    CHECK(t.a.hand().holds(scroll));
    CHECK(t.b.hand().empty());
    CHECK(backpack_count(t.b) == 0);
    CHECK(Item(0).may_give()); /* nothing at all is not a scroll */
    CHECK_FALSE(scroll.may_give());
    CHECK(Item(-5).may_give()); /* nor is a number that is no item */
}

TEST_CASE("giving: holy water hurts the undead and is used up; one who cannot do magic only gets an evil aura")
{
    BlankWorld w;
    Two t(true, false);
    Item water = carry_item(t.a, Carried::hand);

    water->driver = IDR_HOLYWATER;
    water->data[IDD_HOLYWATER_DAMAGE] = 20;
    t.b->flags |= CF_UNDEAD;
    t.b->a_hp = 100000;

    t.a->flags |= CF_NOMAGIC;
    t.a->misc_action = DR_GIVE;
    t.a.give_held_to(t.b);
    CHECK(has(all_told(t.la), "It doesn't work! An evil aura is present."));
    CHECK(t.a->misc_action == DR_IDLE);
    CHECK(t.a.hand().holds(water));
    CHECK(water->used == USE_ACTIVE);
    CHECK(t.b->a_hp == 100000);

    t.a->flags &= ~(unsigned long long)CF_NOMAGIC;
    t.a.give_held_to(t.b);
    CHECK(t.b->a_hp < 100000);
    CHECK(water->used == USE_EMPTY);
    CHECK(t.a.hand().empty());
    CHECK(t.b.hand().empty()); /* not handed over: spent */
}

TEST_CASE("giving: holy water to the living is an item like any other")
{
    BlankWorld w;
    Two t;
    Item water = carry_item(t.a, Carried::hand);

    water->driver = IDR_HOLYWATER;
    t.a.give_held_to(t.b);
    CHECK(t.b.hand().holds(water));
    CHECK(water->used == USE_ACTIVE);
}

TEST_CASE("giving: an item into an empty hand is held by the taker, who is the new carrier")
{
    BlankWorld w;
    Two t;
    Item it = carry_item(t.a, Carried::hand, 0, {.name = "coin purse"});

    t.a.give_held_to(t.b);
    CHECK(t.a->cerrno == ERR_SUCCESS);
    CHECK(t.a.hand().empty());
    CHECK(t.b.hand().holds(it));
    CHECK(it->carried == (unsigned)t.b.nr());
    CHECK(has(all_told(t.la), "You give coin purse to Taker."));
}

TEST_CASE("giving: to a taker whose hand is full the item goes to the first free slot of the backpack")
{
    BlankWorld w;
    Two t;
    Item it = carry_item(t.a, Carried::hand);
    Item busy = carry_item(t.b, Carried::hand);
    Item first = carry_item(t.b, Carried::pack, 0);

    t.a.give_held_to(t.b);
    CHECK(t.a.hand().empty());
    CHECK(t.b.hand().holds(busy));
    CHECK(t.b->item[0] == (unsigned)first.nr());
    CHECK(t.b->item[1] == (unsigned)it.nr());
    CHECK(has(all_told(t.la), "You give thing to Taker."));
}

TEST_CASE("giving: to a taker with a full backpack and a full hand fails, the giver keeps it and stops giving")
{
    BlankWorld w;
    Two t;
    Item it = carry_item(t.a, Carried::hand);

    carry_item(t.b, Carried::hand);
    for (int slot = 0; slot < MAXINV; slot++) {
        carry_item(t.b, Carried::pack, slot);
    }
    t.a->misc_action = DR_GIVE;
    t.a.give_held_to(t.b);
    CHECK(t.a.hand().holds(it));
    CHECK(t.a->misc_action == DR_IDLE);
    const std::string heard = all_told(t.la);
    CHECK_FALSE(has(heard, "You give"));
    CHECK(has(heard, "Taker has no room for it."));

    Two u(true, false, 4); /* an NPC is not told of a gift it did not get: it would hand it back or use it up */
    Item wanted = carry_item(u.a, Carried::hand);

    carry_item(u.b, Carried::hand);
    for (int slot = 0; slot < MAXINV; slot++) {
        carry_item(u.b, Carried::pack, slot);
    }
    u.b->any.awake = 0;
    u.a.give_held_to(u.b);
    CHECK(u.a.hand().holds(wanted));
    CHECK(wanted->used == USE_ACTIVE);
    CHECK(u.b->any.awake == 0);
}

TEST_CASE("giving: an item the gods would take away from a player is given with a warning")
{
    BlankWorld w;
    Two t;
    Item it = carry_item(t.a, Carried::hand);

    it->flags |= IF_SHOPDESTROY;
    t.a.give_held_to(t.b);
    CHECK(has(all_told(t.la), "Beware! The gods see what you're doing."));
    CHECK(t.b.hand().holds(it));

    Two u(true, false, 4); /* an NPC taker earns no warning */
    Item other = carry_item(u.a, Carried::hand);

    other->flags |= IF_SHOPDESTROY;
    u.a.give_held_to(u.b);
    CHECK_FALSE(has(all_told(u.la), "Beware!"));
}

TEST_CASE("storing: the held item goes to the first free backpack slot; money and a full backpack say no")
{
    BlankWorld w;
    Character c = make_player({.name = "Keeper"});
    Item a = carry_item(c, Carried::pack, 0);
    Item b = carry_item(c, Carried::pack, 2);
    Item held = carry_item(c, Carried::hand);

    CHECK(c.store_held() == 1);
    CHECK(c->item[1] == (unsigned)held.nr());
    CHECK(c.hand().empty());
    CHECK(c->item[0] == (unsigned)a.nr());
    CHECK(c->item[2] == (unsigned)b.nr());

    c.hand().hold_money(500);
    CHECK(c.store_held() == -1);
    CHECK(c.hand().money() == 500);

    c.hand().clear();
    for (int slot = 0; slot < MAXINV; slot++) {
        if (!c->item[slot]) {
            carry_item(c, Carried::pack, slot);
        }
    }
    Item last = carry_item(c, Carried::hand);

    CHECK(c.store_held() == -1);
    CHECK(c.hand().holds(last));
}

TEST_CASE("wearing: the item in the hand trades places with what is worn in the slot, and a slot out of range says no")
{
    BlankWorld w;
    Character c = make_player({.name = "Wearer"});
    Item hat = carry_item(c, Carried::hand, 0, {.placement = PL_HEAD});
    Item old = carry_item(c, Carried::worn, WN_HEAD, {.placement = PL_HEAD});

    CHECK(c.swap_worn(WN_HEAD) == WN_HEAD);
    CHECK(c->worn[WN_HEAD] == (unsigned)hat.nr());
    CHECK(c.hand().holds(old));
    CHECK(c.swap_worn(WN_HEAD) == WN_HEAD); /* and back */
    CHECK(c->worn[WN_HEAD] == (unsigned)old.nr());
    CHECK(c.swap_worn(-1) == -1);
    CHECK(c.swap_worn(MAXWORN) == -1);
    c.hand().clear();
    CHECK(c.swap_worn(WN_HEAD) == WN_HEAD); /* an empty hand takes off */
    CHECK(c->worn[WN_HEAD] == 0);
    c.hand().hold_money(5);
    CHECK(c.swap_worn(WN_HEAD) == -1);
}

TEST_CASE("wearing: an item goes only into a slot that fits its placement, a ring into either ring slot")
{
    BlankWorld w;
    Character c = make_player({.name = "Wearer"});
    struct Row {
        int slot;
        int placement;
    };
    const Row rows[] = {{WN_HEAD, PL_HEAD},    {WN_NECK, PL_NECK},   {WN_BODY, PL_BODY},  {WN_ARMS, PL_ARMS},
                        {WN_BELT, PL_BELT},    {WN_LEGS, PL_LEGS},   {WN_FEET, PL_FEET},  {WN_LHAND, PL_SHIELD},
                        {WN_RHAND, PL_WEAPON}, {WN_CLOAK, PL_CLOAK}, {WN_RRING, PL_RING}, {WN_LRING, PL_RING}};

    for (const Row &r : rows) {
        for (const Row &other : rows) {
            Item it = carry_item(c, Carried::hand, 0, {.placement = (unsigned short)other.placement});
            const bool fits = other.placement == r.placement;

            INFO("slot ", r.slot, " placement ", other.placement);
            CHECK(it.fits_slot(r.slot) == fits);
            CHECK((c.swap_worn(r.slot) == r.slot) == fits);
            if (fits) {
                c.swap_worn(r.slot); /* take it back off */
            }
            c.hand().clear();
            it->used = USE_EMPTY;
            c->worn[r.slot] = 0;
        }
    }
    Item thing = carry_item(c, Carried::hand, 0, {.placement = PL_RING | PL_HEAD});

    CHECK(thing.fits_slot(WN_HEAD));
    CHECK(thing.fits_slot(WN_LRING));
    CHECK_FALSE(thing.fits_slot(WN_BELT));
    CHECK_FALSE(thing.fits_slot(12)); /* a slot nothing is worn in */
}

TEST_CASE("wearing: an item that asks for more of an attribute than the wearer has is refused, each attribute with its "
          "own words")
{
    BlankWorld w;
    Character c = make_player({.name = "Wearer", .attrib = 20});
    Listener ear(MAXPLAYER - 1);
    const char *words[MAXATTRIB] = {"not brave enough", "not determined enough", "not intuitive enough",
                                    "not agile enough", "not strong enough"};

    ear.attach(c.nr());
    for (int m = 0; m < MAXATTRIB; m++) {
        Item it = carry_item(c, Carried::hand, 0, {.placement = PL_HEAD});

        it->attrib[m][IB_REQUIRED] = 21;
        CHECK(c.swap_worn(WN_HEAD) == -1);
        CHECK(has(all_told(ear), (std::string("You're ") + words[m] + " to use that.").c_str()));
        it->attrib[m][IB_REQUIRED] = 20; /* exactly what he has is enough */
        CHECK(c.swap_worn(WN_HEAD) == WN_HEAD);
        c.swap_worn(WN_HEAD);
        c.hand().clear();
        it->used = USE_EMPTY;
    }
}

TEST_CASE("wearing: a skill the item asks for must be known, and known well enough; hit points, endurance and mana too")
{
    BlankWorld w;
    Character c = make_player({.name = "Wearer", .skill = 0, .hp = 50, .end = 60, .mana = 70});
    Listener ear(MAXPLAYER - 1);

    ear.attach(c.nr());
    c->skill[SK_SWORD][ST_BARE] = 30;

    Item it = carry_item(c, Carried::hand, 0, {.placement = PL_HEAD});

    it->skill[SK_SWORD][IB_REQUIRED] = 31;
    CHECK(c.swap_worn(WN_HEAD) == -1);
    CHECK(has(all_told(ear), "You don't know how to use that."));
    it->skill[SK_SWORD][IB_REQUIRED] = 30;
    CHECK(c.swap_worn(WN_HEAD) == WN_HEAD);
    c.swap_worn(WN_HEAD);

    it->skill[SK_SWORD][IB_REQUIRED] = 0;
    it->skill[SK_DAGGER][IB_REQUIRED] = 1; /* a skill he has none of at all */
    CHECK(c.swap_worn(WN_HEAD) == -1);
    CHECK(has(all_told(ear), "You don't know how to use that."));
    it->skill[SK_DAGGER][IB_REQUIRED] = 0;

    it->hp[IB_REQUIRED] = 51;
    CHECK(c.swap_worn(WN_HEAD) == -1);
    CHECK(has(all_told(ear), "You don't have enough life force to use that."));
    it->hp[IB_REQUIRED] = 50;
    it->end[IB_REQUIRED] = 61;
    CHECK(c.swap_worn(WN_HEAD) == -1);
    CHECK(has(all_told(ear), "You don't have enough endurance to use that."));
    it->end[IB_REQUIRED] = 60;
    it->mana[IB_REQUIRED] = 71;
    CHECK(c.swap_worn(WN_HEAD) == -1);
    CHECK(has(all_told(ear), "You don't have enough mana to use that."));
    it->mana[IB_REQUIRED] = 70;
    CHECK(c.swap_worn(WN_HEAD) == WN_HEAD);
}

TEST_CASE("wearing: the weapons of one kindred hurt the wearer of another")
{
    BlankWorld w;
    struct Row {
        int driver;
        unsigned kindred_flags; /* the wearer's, besides male mercenary */
        bool ok;
    };
    const Row rows[] = {
            {IDR_SKUAWEAPON, 0, true},           {IDR_SKUAWEAPON, KIN_PURPLE, false},
            {IDR_PURPLEWEAPON, 0, false},        {IDR_PURPLEWEAPON, KIN_PURPLE, true},
            {IDR_SEYANSWORD, 0, false},          {IDR_SEYANSWORD, KIN_SEYAN_DU, true},
            {IDR_SEYANSWORD, KIN_PURPLE, false},
    };
    int row = 0;

    for (const Row &r : rows) {
        Character c = make_player({.name = "Wearer",
                                   .kindred = KIN_MERCENARY | KIN_MALE | r.kindred_flags,
                                   .x = ARENA_X,
                                   .y = ARENA_Y + 2 * row++});
        Listener ear(MAXPLAYER - 1);

        ear.attach(c.nr());
        carry_item(c, Carried::hand, 0, {.driver = r.driver, .placement = PL_WEAPON});

        INFO("driver ", r.driver, " kindred ", r.kindred_flags);
        CHECK((c.swap_worn(WN_RHAND) == WN_RHAND) == r.ok);
        CHECK(has(all_told(ear), "Ouch. That hurt.") == !r.ok);
        c.hand().clear();
        ear.c.state = LoginState::normal;
    }
}

TEST_CASE("wearing: an item that asks for a rank is for those of that rank or higher")
{
    BlankWorld w;
    Character c = make_player({.name = "Wearer"});
    Listener ear(MAXPLAYER - 1);
    Item it = carry_item(c, Carried::hand, 0, {.placement = PL_HEAD});

    ear.attach(c.nr());
    c->points_tot = Ranks::start[4];
    c.update();
    const int rank = c.rank();

    REQUIRE(rank > 0);
    it->min_rank = (decltype(it->min_rank))(rank + 1);
    CHECK(c.swap_worn(WN_HEAD) == -1);
    CHECK(has(all_told(ear), "You're not experienced enough to use that."));
    it->min_rank = (decltype(it->min_rank))rank;
    CHECK(c.swap_worn(WN_HEAD) == WN_HEAD);
}

TEST_CASE("wearing: a two-handed weapon needs the shield hand free, and nothing goes in the shield hand beside one")
{
    BlankWorld w;
    Character c = make_player({.name = "Wearer"});
    Item sword = carry_item(c, Carried::hand, 0, {.placement = PL_WEAPON | PL_TWOHAND});
    Item shield = carry_item(c, Carried::worn, WN_LHAND, {.placement = PL_SHIELD});

    CHECK(c.swap_worn(WN_RHAND) == -1); /* the shield is in the way */
    CHECK(c.hand().holds(sword));
    c->worn[WN_LHAND] = 0;
    CHECK(c.swap_worn(WN_RHAND) == WN_RHAND);
    c.hand().hold(shield);
    CHECK(c.swap_worn(WN_LHAND) == -1); /* and the sword is in the way */
    CHECK(c.hand().holds(shield));
    c->worn[WN_RHAND] = 0;
    CHECK(c.swap_worn(WN_LHAND) == WN_LHAND);

    carry_item(c, Carried::hand, 0, {.placement = PL_WEAPON}); /* one-handed beside a shield */

    CHECK(c.swap_worn(WN_RHAND) == WN_RHAND);
}

TEST_CASE("wearing: a personal item binds to the first to wear it, engraves his name, and is refused to others")
{
    BlankWorld w;
    Character c = make_player({.name = "Owner"});
    Character other = make_player({.name = "Other", .x = ARENA_X + 2, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1), ear2(MAXPLAYER - 2);

    ear.attach(c.nr());
    ear2.attach(other.nr());
    Item ring = carry_item(c, Carried::hand, 0, {.name = "family ring", .driver = IDR_PERSONAL, .placement = PL_RING});

    PersonalData(ring).set_owner(0);
    CHECK(c.swap_worn(WN_LRING) == WN_LRING);
    CHECK(PersonalData(ring).owner() == (unsigned)c.nr());
    CHECK(has(ring->description, "Engraved in it are the letters \"Owner\"."));

    c.swap_worn(WN_LRING); /* off again: his own, no second engraving */
    const std::string engraved = ring->description;

    CHECK(c.swap_worn(WN_LRING) == WN_LRING);
    CHECK(engraved == ring->description);

    c->worn[WN_LRING] = 0;
    other.hand().hold(ring);
    CHECK(other.swap_worn(WN_LRING) == -1);
    CHECK(has(all_told(ear2), "The gods frown at your attempt to wear another ones family ring."));
    CHECK(PersonalData(ring).owner() == (unsigned)c.nr());
}

TEST_CASE("wearing: a description with no room for the engraving is left as it is, but the item is still bound")
{
    BlankWorld w;
    Character c = make_player({.name = "Owner"});

    /* " Engraved in it are the letters \"Owner\"." is 40 characters: the whole must stay under 200 */
    for (int length : {159, 160}) {
        Item ring = carry_item(c, Carried::hand, 0, {.driver = IDR_PERSONAL, .placement = PL_RING});

        memset(ring->description, 'x', (size_t)length);
        ring->description[length] = 0;
        INFO("length ", length);
        CHECK(c.swap_worn(WN_LRING) == WN_LRING);
        CHECK(PersonalData(ring).owner() == (unsigned)c.nr());
        CHECK((strlen(ring->description) == (size_t)length) == (length == 160));
        c->worn[WN_LRING] = 0;
        c.hand().clear();
    }
}

TEST_CASE("sorting: items before empty slots, then by the letters given, by value and by template")
{
    BlankWorld w;
    Character c = make_player({.name = "Sorter"});
    Listener ear(MAXPLAYER - 1);

    ear.attach(c.nr());
    auto put = [&](int slot, unsigned long long flags, unsigned value, int temp, int hp = 0, int end = 0,
                   int mana = 0) {
        Item it = carry_item(c, Carried::pack, slot, {.flags = flags | IF_TAKE, .value = value});

        it->temp = (decltype(it->temp))temp;
        it->hp[IB_WORN] = (short)hp;
        it->end[IB_WORN] = (short)end;
        it->mana[IB_WORN] = (short)mana;
        return it.nr();
    };
    auto order = [&] {
        std::vector<int> v;

        for (int slot = 0; slot < MAXINV; slot++) {
            v.push_back((int)c->item[slot]);
        }
        return v;
    };
    auto clear = [&] {
        for (int slot = 0; slot < MAXINV; slot++) {
            c->item[slot] = 0;
        }
    };

    /* by value, highest first, when no order is given; equal values by template */
    clear();
    const int cheap = put(0, 0, 10, 5), rich = put(3, 0, 900, 5), twin_low = put(5, 0, 50, 2),
              twin_high = put(7, 0, 50, 9);
    c->flags &= ~CF_UPDATE;
    c.sort_inventory("");
    CHECK(c.has(CF_UPDATE)); /* the player sees it */
    CHECK(order()[0] == rich);
    CHECK(order()[1] == twin_low);
    CHECK(order()[2] == twin_high);
    CHECK(order()[3] == cheap);
    CHECK(order()[4] == 0);

    /* weapons first, armor first, potions (use-and-destroy) first: each its own letter */
    struct Row {
        const char *letters;
        unsigned long long flag;
    };
    for (const Row &r : {Row{"w", IF_WEAPON}, Row{"a", IF_ARMOR}, Row{"p", IF_USEDESTROY}}) {
        clear();
        const int plain = put(0, 0, 900, 1), special = put(1, r.flag, 10, 1);

        c.sort_inventory(r.letters);
        CHECK(order()[0] == special);
        CHECK(order()[1] == plain);
    }

    /* the bonuses worn: hit points, endurance, mana, the most first */
    clear();
    int a = put(0, 0, 1, 1, 5, 0, 0), b = put(1, 0, 1, 1, 9, 0, 0);

    c.sort_inventory("h");
    CHECK(order()[0] == b);
    CHECK(order()[1] == a);
    clear();
    a = put(0, 0, 1, 1, 0, 5, 0);
    b = put(1, 0, 1, 1, 0, 9, 0);
    c.sort_inventory("e");
    CHECK(order()[0] == b);
    clear();
    a = put(0, 0, 1, 1, 0, 0, 5);
    b = put(1, 0, 1, 1, 0, 0, 9);
    c.sort_inventory("m");
    CHECK(order()[0] == b);

    /* letters in turn: the first that tells them apart decides */
    clear();
    const int weak_weapon = put(0, IF_WEAPON, 1, 1), strong_armor = put(1, IF_ARMOR, 500, 1);

    c.sort_inventory("wa");
    CHECK(order()[0] == weak_weapon);
    c.sort_inventory("aw");
    CHECK(order()[0] == strong_armor);
    c.sort_inventory("vw"); /* by value first */
    CHECK(order()[0] == strong_armor);
    c.sort_inventory("xyz"); /* letters nobody knows leave the fallback */
    CHECK(order()[0] == strong_armor);
}

namespace {

constexpr int SALE_TEMPLATE = FIXTURE_ITEM_TEMPLATE - 1;

/* a merchant who buys weapons: his stock is made from the template he sells, so nothing is restocked or thrown out */
struct Shopping {
    Character shopper, keeper;
    Listener ear{MAXPLAYER - 1};

    explicit Shopping(unsigned long long buys = IF_WEAPON, bool body = false)
    {
        define_item_template(SALE_TEMPLATE, {.name = "ware", .flags = IF_TAKE | buys});
        shopper = make_player({.name = "Buyer", .x = ARENA_X, .y = ARENA_Y});
        keeper = make_npc({.name = "Keeper", .flags = body ? CF_BODY : CF_MERCHANT, .x = ARENA_X + 1, .y = ARENA_Y});
        keeper->npc.sale[0] = SALE_TEMPLATE;
        ear.attach(shopper.nr());
    }
    /* one of the merchant's wares in a slot of his backpack, worth value */
    Item stock(int slot, unsigned value)
    {
        Item it = Item::create(SALE_TEMPLATE);

        it->value = value;
        it->carried = (unsigned)keeper.nr();
        keeper->item[slot] = (unsigned)it.nr();
        return it;
    }
    void trade(int nr)
    {
        Shop(keeper).trade(shopper, nr);
    }
};

} // namespace

TEST_CASE(
        "bartering: what a merchant asks is four times the value less what the skill saves, never less than the value")
{
    BlankWorld w;
    Character c = make_player({.name = "Haggler"});
    struct Row {
        int skill, value, asks, pays;
    };
    const Row rows[] = {
            {0, 1000, 4000, 250},    {50, 1000, 3000, 500},   {75, 1000, 2500, 625},
            {100, 1000, 2000, 750},  {150, 1000, 1000, 1000}, {200, 1000, 1000, 1000},
            {250, 1000, 1000, 1000}, {100, 7, 14, 4},         {0, 0, 0, 0},
            {0, 3, 12, 0},           {255, 1, 1, 1},
    };

    for (const Row &r : rows) {
        c->skill[SK_BARTER][ST_TOTAL] = (decltype(c->skill[0][0]))r.skill;
        INFO("skill ", r.skill, " value ", r.value);
        CHECK(Shop::barter(c, r.value, 1) == r.asks);
        CHECK(Shop::barter(c, r.value, 0) == r.pays);
    }
}

TEST_CASE("shop: a merchant buys what is of the kind he sells and pays by the skill, and writes it down")
{
    BlankWorld w;
    Shopping s;

    s.shopper->skill[SK_BARTER][ST_TOTAL] = 100;
    s.keeper->gold = 100000;
    s.shopper->gold = 7;
    Item sword =
            carry_item(s.shopper, Carried::hand, 0, {.name = "sword", .flags = IF_TAKE | IF_WEAPON, .value = 1000});

    s.trade(0);
    CHECK(s.shopper->gold == 7 + 750);
    CHECK(s.keeper->gold == 100000); /* legacy: a merchant only needs the gold to be able to pay, and keeps it */
    CHECK(s.shopper.hand().empty());
    CHECK(sword->carried == (unsigned)s.keeper.nr());
    CHECK(has(all_told(s.ear), "You sold a sword for 7G 50S."));
}

TEST_CASE("shop: what a merchant buys with no room left among his wares is gone, not left without an owner")
{
    BlankWorld w;
    Shopping s;

    for (int slot = 0; slot < MAXINV; slot++) {
        if (!s.keeper->item[slot]) {
            carry_item(s.keeper, Carried::pack, slot, {.flags = IF_TAKE | IF_WEAPON});
        }
    }
    s.keeper->gold = 100000;
    Item sword = carry_item(s.shopper, Carried::hand, 0, {.name = "sword", .flags = IF_TAKE | IF_WEAPON, .value = 100});

    s.trade(0);
    CHECK(has(all_told(s.ear), "You sold a sword"));
    CHECK(sword->used == USE_EMPTY);
}

TEST_CASE("shop: a merchant buys armor, magic and miscellany only when his own wares are of that kind")
{
    BlankWorld w;
    Shopping s;
    const unsigned long long kinds[] = {IF_ARMOR, IF_WEAPON, IF_MAGIC, IF_MISC};

    s.keeper->gold = 1000000;
    for (int sells = 0; sells < 4; sells++) {
        for (int brought = 0; brought < 4; brought++) {
            define_item_template(SALE_TEMPLATE, {.name = "ware", .flags = IF_TAKE | kinds[sells]});
            s.shopper.hand().clear();
            carry_item(s.shopper, Carried::hand, 0, {.flags = IF_TAKE | kinds[brought], .value = 100});
            told(s.ear);
            s.trade(0);
            INFO("sells ", sells, " brought ", brought);
            CHECK(s.shopper.hand().empty() == (sells == brought));
            CHECK(has(all_told(s.ear), "Keeper doesn't buy those.") == (sells != brought));
            for (int slot = 0; slot < MAXINV; slot++) { /* what he bought is not stock to keep */
                s.keeper->item[slot] = 0;
            }
        }
    }
}

TEST_CASE("shop: money cannot be sold, and a merchant without the gold says he cannot afford it and keeps nothing")
{
    BlankWorld w;
    Shopping s;

    s.shopper.hand().hold_money(300);
    s.trade(0);
    CHECK(has(all_told(s.ear), "You want to sell money? Weird!"));
    CHECK(s.shopper.hand().money() == 300);

    s.shopper.hand().clear();
    Item tail = carry_item(s.shopper, Carried::hand, 0, {.driver = IDR_QUESTITEM, .value = 1000});

    s.trade(0);
    CHECK(has(all_told(s.ear), "You still need that for a quest."));
    CHECK(s.shopper.hand().holds(tail));
    s.shopper.hand().clear();
    Item sword = carry_item(s.shopper, Carried::hand, 0, {.flags = IF_TAKE | IF_WEAPON, .value = 1000});

    const int price = Shop::barter(s.shopper, 1000, 0);

    s.keeper->gold = price - 1;
    s.trade(0);
    CHECK(has(all_told(s.ear), "Keeper cannot afford that."));
    CHECK(s.shopper.hand().holds(sword));
    s.keeper->gold = price;
    s.trade(0);
    CHECK(s.shopper.hand().empty());
    CHECK(s.keeper->gold == price); /* and still has it */
}

TEST_CASE("shop: buying takes the price in gold, and moves the ware to the buyer")
{
    BlankWorld w;
    Shopping s;
    Item ware = s.stock(5, 1000);

    s.shopper->skill[SK_BARTER][ST_TOTAL] = 100; /* he asks 2000 */
    s.shopper->gold = 1999;
    s.trade(5);
    CHECK(has(all_told(s.ear), "You cannot afford that."));
    CHECK(s.keeper->item[5] == (unsigned)ware.nr());
    CHECK(s.shopper->gold == 1999);

    s.shopper->gold = 2005;
    s.trade(5);
    CHECK(s.shopper->gold == 5);
    CHECK(s.keeper->item[5] == 0);
    CHECK(s.shopper->item[0] == (unsigned)ware.nr());
    CHECK(ware->carried == (unsigned)s.shopper.nr());
    CHECK(has(all_told(s.ear), "You bought a ware for 20G 0S."));

    s.trade(6); /* an empty slot: nothing happens */
    CHECK(s.shopper->gold == 5);
}

TEST_CASE("shop: a buyer with a full backpack keeps his gold and the merchant keeps the ware")
{
    BlankWorld w;
    Shopping s;
    Item ware = s.stock(0, 100);

    for (int slot = 0; slot < MAXINV; slot++) {
        carry_item(s.shopper, Carried::pack, slot);
    }
    s.shopper->gold = 100000;
    s.trade(0);
    CHECK(s.shopper->gold == 100000);
    CHECK(s.keeper->item[0] == (unsigned)ware.nr());
    CHECK(has(all_told(s.ear), "You cannot buy the ware because your inventory is full."));
}

TEST_CASE("shop: nothing is traded with one who is out of sight, is no merchant or body, or at a slot that does not "
          "exist")
{
    BlankWorld w;
    Shopping s;
    Item ware = s.stock(0, 100);

    s.shopper->gold = 100000;
    for (int nr : {-1, 2 * 62, 2 * 62 + 5, 1000}) {
        s.trade(nr);
        CHECK(s.keeper->item[0] == (unsigned)ware.nr());
    }
    Shop(Character()).trade(s.shopper, 0); /* nobody at all */
    CHECK(s.keeper->item[0] == (unsigned)ware.nr());

    s.keeper->flags &= ~(unsigned long long)CF_MERCHANT; /* a plain NPC */
    s.trade(0);
    CHECK(s.keeper->item[0] == (unsigned)ware.nr());
    CHECK(s.shopper->gold == 100000);
    s.keeper->flags |= CF_MERCHANT;

    /* a merchant far away, out of sight: no deal */
    Character far = make_npc({.name = "Far", .flags = CF_MERCHANT, .x = ARENA_X + 60, .y = ARENA_Y});
    Item farware = Item::create(SALE_TEMPLATE);

    far->npc.sale[0] = SALE_TEMPLATE;
    farware->carried = (unsigned)far.nr();
    far->item[0] = (unsigned)farware.nr();
    Shop(far).trade(s.shopper, 0);
    CHECK(far->item[0] == (unsigned)farware.nr());
    CHECK(s.shopper->gold == 100000);
}

TEST_CASE("shop: it is open to who stands within the talking range on the same side of the wall, and closes behind him")
{
    BlankWorld w;
    ClientPlayer me;
    Character keeper = make_npc({.name = "Keeper", .flags = CF_MERCHANT, .x = ARENA_X + 1, .y = ARENA_Y});
    define_item_template(SALE_TEMPLATE, {.name = "ware", .flags = IF_TAKE | IF_WEAPON});
    Item ware = Item::create(SALE_TEMPLATE);
    const auto keeper_at = [&keeper](int distance) {
        keeper.transfer_to(ARENA_X + distance, ARENA_Y);
    };
    const auto shows = [](const std::vector<merc_Envelope> &got) {
        const merc_Envelope *e = find_message(got, merc_Envelope_look_at_tag);
        return e && e->body.look_at.extended && find_message(got, merc_Envelope_look_slots_tag);
    };
    const auto closes = [&keeper](const std::vector<merc_Envelope> &got) {
        const merc_Envelope *e = find_message(got, merc_Envelope_quest_list_tag);
        return e && e->body.quest_list.cn == (unsigned)keeper.nr() && e->body.quest_list.row_count == 0;
    };
    const unsigned co = (unsigned)keeper.nr();
    struct Row {
        const char *what;
        int distance;
        bool his_roof, my_roof, open;
    };
    const Row rows[] = {{"beside him", 1, false, false, true},
                        {"at the end of the range", TALK_RANGE, false, false, true},
                        {"one tile too far", TALK_RANGE + 1, false, false, false},
                        {"from the street", 2, true, false, false},
                        {"from a house", 2, false, true, false},
                        {"both indoors", 2, true, true, true}};

    keeper->npc.sale[0] = SALE_TEMPLATE;
    ware->carried = co;
    ware->value = 100;
    me.c->gold = 0;
    keeper->item[0] = (unsigned)ware.nr();
    for (const Row &r : rows) {
        INFO("where: ", r.what);
        keeper_at(r.distance);
        REQUIRE(me.c.distance_to(keeper) == r.distance);
        for (const auto &[c, roof] : {std::pair{keeper, r.his_roof}, std::pair{me.c, r.my_roof}}) {
            Tile t(c.pos());
            t->flags = roof ? t->flags | MF_INDOORS : t->flags & ~MF_INDOORS;
            t->light = 200;
        }
        REQUIRE(me.c.sees(keeper));
        std::vector<merc_Envelope> got = me.answers(ask_look(co));
        CHECK(shows(got) == r.open);
        CHECK(has(text_of(got), "You must come closer to talk to Keeper.") == !r.open);
        got = me.answers(ask_shop_again(co));
        CHECK(shows(got) == r.open);
        CHECK(closes(got) == !r.open);
        CHECK((Shop(keeper).item_at(me.c, 0).nr() == ware.nr()) == r.open);
        CHECK(has(me.send(ask(merc_Envelope_shop_tag, [&](auto &b) { b.shop = {co, false, 0}; })), "cannot afford") ==
              r.open);
    }
}

TEST_CASE("shop: looking at a ware shows its name and description and costs nothing")
{
    BlankWorld w;
    Shopping s;
    Item ware = s.stock(3, 100);

    copy_text(ware->name, "fine blade");
    copy_text(ware->description, "It is sharp.");
    s.shopper->gold = 5000;
    s.trade(62 + 3);
    const std::string said = all_told(s.ear);

    CHECK(has(said, "fine blade:"));
    CHECK(has(said, "It is sharp."));
    CHECK(ware->carried == (unsigned)s.keeper.nr()); /* still his (the shelves are sorted by value after a trade) */
    CHECK(s.shopper->gold == 5000);
    CHECK(backpack_count(s.shopper) == 0);
    s.trade(62 + 4);  /* nothing there */
    s.trade(62 + 40); /* a worn slot of a merchant: nothing */
    CHECK_FALSE(has(all_told(s.ear), "fine blade:"));
}

TEST_CASE("looting: from a body next to him a player takes any item for nothing, the gold, and what is in its hand")
{
    BlankWorld w;
    Shopping s(IF_WEAPON, true);
    Item pack = s.stock(2, 100);
    Item worn = carry_item(s.keeper, Carried::worn, WN_HEAD, {.name = "helm"});
    Item held = carry_item(s.keeper, Carried::hand, 0, {.name = "torch"});

    s.keeper->gold = 777;
    s.shopper->gold = 1;
    s.trade(2);
    CHECK(s.shopper->item[0] == (unsigned)pack.nr());
    CHECK(s.keeper->item[2] == 0);
    CHECK(has(all_told(s.ear), "You took a ware."));
    s.trade(MAXINV + WN_HEAD);
    CHECK(s.shopper->item[1] == (unsigned)worn.nr());
    CHECK(s.keeper->worn[WN_HEAD] == 0);
    CHECK(has(all_told(s.ear), "You took a helm."));
    s.trade(60);
    CHECK(s.shopper->item[2] == (unsigned)held.nr());
    CHECK(s.keeper.hand().empty());
    CHECK(has(all_told(s.ear), "You took a torch."));
    s.trade(61);
    CHECK(s.shopper->gold == 778);
    CHECK(s.keeper->gold == 0);
    CHECK(has(all_told(s.ear), "You took 7G 77S."));
    s.trade(61); /* nothing left to take */
    CHECK(s.shopper->gold == 778);
}

TEST_CASE("looting: a full backpack and a full hand leave everything on the body and tell why")
{
    BlankWorld w;
    Shopping s(IF_WEAPON, true);
    Item pack = s.stock(0, 100);
    Item worn = carry_item(s.keeper, Carried::worn, WN_HEAD, {.name = "helm"});
    Item held = carry_item(s.keeper, Carried::hand, 0, {.name = "torch"});

    carry_item(s.shopper, Carried::hand);
    for (int slot = 0; slot < MAXINV; slot++) {
        carry_item(s.shopper, Carried::pack, slot);
        if (slot) {
            carry_item(s.keeper, Carried::pack, slot);
        }
    }
    for (int nr : {0, MAXINV + WN_HEAD, 60}) {
        s.trade(nr);
    }
    const std::string said = all_told(s.ear);

    CHECK(has(said, "You cannot take the ware because your inventory is full."));
    CHECK(has(said, "You cannot take the helm because your inventory is full."));
    CHECK(has(said, "You cannot take the torch because your inventory is full."));
    /* all three are where they were, although the body's backpack has no room for them either */
    CHECK(s.keeper->item[0] == (unsigned)pack.nr());
    CHECK(s.keeper->worn[WN_HEAD] == (unsigned)worn.nr());
    CHECK(s.keeper.hand().holds(held));
    for (Item it : {pack, worn, held}) {
        CHECK(it->carried == (unsigned)s.keeper.nr());
    }
    CHECK(backpack_count(s.shopper) == MAXINV);
}

TEST_CASE("looting: a body two steps away, or one that looks like a body but is not marked, is out of reach")
{
    BlankWorld w;
    Shopping s(IF_WEAPON, true);
    Item pack = s.stock(0, 100);

    s.keeper.hand().clear();
    s.keeper->gold = 50;
    s.keeper->x = ARENA_X + 2;
    s.trade(0);
    CHECK(s.keeper->item[0] == (unsigned)pack.nr());
    s.trade(61);
    CHECK(s.keeper->gold == 50);
    CHECK(Shop(s.keeper).item_at(s.shopper, 0).nr() == 0);

    s.keeper->x = ARENA_X + 1; /* a diagonal step is two away */
    s.keeper->y = ARENA_Y + 1;
    s.trade(0);
    CHECK(s.keeper->item[0] == (unsigned)pack.nr());
}

TEST_CASE("looting: looking at what is on a body, in the backpack, worn or in the hand, shows it without taking it")
{
    BlankWorld w;
    Shopping s(IF_WEAPON, true);
    Item pack = s.stock(1, 100);
    Item worn = carry_item(s.keeper, Carried::worn, WN_HEAD, {.name = "helm"});
    Item held = carry_item(s.keeper, Carried::hand, 0, {.name = "torch"});

    copy_text(pack->description, "A pack thing.");
    copy_text(worn->description, "A worn thing.");
    copy_text(held->description, "A held thing.");
    s.keeper->spell[0] = (unsigned)Item::create(SALE_TEMPLATE).nr(); /* beyond the worn slots: never described */
    copy_text(Item(s.keeper->spell[0])->name, "hidden spell");
    copy_text(Item(s.keeper->spell[0])->description, "A hidden spell.");

    s.trade(62 + 1);
    CHECK(has(all_told(s.ear), "A pack thing."));
    s.trade(62 + MAXINV + WN_HEAD);
    CHECK(has(all_told(s.ear), "A worn thing."));
    s.trade(62 + 60);
    const std::string said = all_told(s.ear);

    CHECK(has(said, "A held thing."));
    CHECK_FALSE(has(said, "hidden spell"));
    CHECK(s.keeper->item[1] == (unsigned)pack.nr());
    CHECK(s.keeper->worn[WN_HEAD] == (unsigned)worn.nr());
    CHECK(s.keeper.hand().holds(held));
}

TEST_CASE("shop slots: the ware at a slot of a merchant or body, seen only from where a trade would work")
{
    BlankWorld w;
    Shopping s(IF_WEAPON, true);
    Item pack = s.stock(1, 100);
    Item worn = carry_item(s.keeper, Carried::worn, WN_BODY, {.name = "mail"});
    Item held = carry_item(s.keeper, Carried::hand, 0, {.name = "torch"});
    Shop shop(s.keeper);

    CHECK(shop.item_at(s.shopper, 1).nr() == pack.nr());
    CHECK(shop.item_at(s.shopper, MAXINV + WN_BODY).nr() == worn.nr());
    CHECK(shop.item_at(s.shopper, 60).nr() == held.nr());
    CHECK(shop.item_at(s.shopper, 61).nr() == 0); /* the gold has no item */
    CHECK(shop.item_at(s.shopper, -1).nr() == 0);
    CHECK(shop.item_at(s.shopper, 62).nr() == 0);

    s.keeper->flags =
            (s.keeper->flags & ~(unsigned long long)CF_BODY) | CF_MERCHANT; /* a merchant: the backpack only */
    CHECK(shop.item_at(s.shopper, 1).nr() == pack.nr());
    CHECK(shop.item_at(s.shopper, MAXINV + WN_BODY).nr() == 0);
    CHECK(shop.item_at(s.shopper, 60).nr() == 0);

    s.keeper->flags &= ~(unsigned long long)CF_MERCHANT; /* neither */
    CHECK(shop.item_at(s.shopper, 1).nr() == 0);
}

namespace {

/* what a player says (a line starting with # is a command), with the flood counter reset */
void say_as(Character c, const char *text)
{
    char buf[128];

    snprintf(buf, sizeof(buf), "%s", text);
    c->player.say_count = 0;
    c.say(buf);
}

/* the ground the character stands on is a bank's */
void in_a_bank(Character c)
{
    Tile::at(c->x, c->y)->flags |= MF_BANK;
}

} // namespace

TEST_CASE("depot: the rent of an item is one, a sixteen-hundredth of its value, its power cubed over sixteen thousand, "
          "and twenty thousand more when the labyrinth takes it")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    struct Row {
        unsigned value;
        int power;
        bool laby;
        int rent;
    };
    const Row rows[] = {
            {0, 0, false, 1},    {1599, 0, false, 1},     {1600, 0, false, 2}, {3200, 0, false, 3},
            {0, 25, false, 1},   {0, 26, false, 2},       {0, 40, false, 5},   {1600000, 0, false, 1001},
            {0, 0, true, 20001}, {4800, 40, true, 20008},
    };

    for (const Row &r : rows) {
        Item it = carry_item(c, Carried::pack, 0, {.value = r.value});

        it->power = (decltype(it->power))r.power;
        if (r.laby) {
            it->flags |= IF_LABYDESTROY;
        }
        INFO("value ", r.value, " power ", r.power);
        CHECK(Depot::cost(it) == r.rent);
        it->used = USE_EMPTY;
        c->item[0] = 0;
    }
}

TEST_CASE("depot: items are added to the first free slot of 62, the rent is the sum, a full depot takes no more")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Item a = carry_item(c, Carried::pack, 0, {.value = 3200});
    Item b = carry_item(c, Carried::pack, 1, {.value = 1600});

    CHECK(Depot(c).rent() == 0);
    CHECK(Depot(c).add(a));
    CHECK(Depot(c).add(b));
    CHECK(c->depot[0] == (unsigned)a.nr());
    CHECK(c->depot[1] == (unsigned)b.nr());
    CHECK(Depot(c).rent() == 3 + 2);
    c->depot[0] = 0;
    Item c2 = carry_item(c, Carried::pack, 2);

    CHECK(Depot(c).add(c2)); /* the gap is filled first */
    CHECK(c->depot[0] == (unsigned)c2.nr());
    for (int slot = 0; slot < MAXDEPOT; slot++) {
        if (!c->depot[slot]) {
            c->depot[slot] = (unsigned)carry_item(c, Carried::pack, 3).nr();
        }
    }
    CHECK_FALSE(Depot(c).add(carry_item(c, Carried::pack, 4)));
}

TEST_CASE("depot: rent is paid from the bank; when it is not enough the cheapest items are sold at half their value")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Item rich = carry_item(c, Carried::pack, 0, {.name = "rich", .value = 160000}); /* rent 101 */
    Item mid = carry_item(c, Carried::pack, 1, {.name = "mid", .value = 16000});    /* rent 11 */
    Item low = carry_item(c, Carried::pack, 2, {.name = "low", .value = 1600});     /* rent 2 */

    Depot(c).add(rich);
    Depot(c).add(mid);
    Depot(c).add(low);
    CHECK(Depot(c).rent() == 114);

    c->player.bank = 114;
    Depot(c).pay_rent();
    CHECK(c->player.bank == 0);
    CHECK(c->depot_cost == 114);
    CHECK(c->depot_sold == 0);

    c->depot_cost = 0;
    c->player.bank = 112; /* two short: the cheapest goes, for 800, and pays it twice over */
    Depot(c).pay_rent();
    CHECK(low->used == USE_EMPTY);
    CHECK(c->depot_sold == 1);
    CHECK(c->player.bank == 112 + 800 - 112); /* the rent that is left is 112 */
    CHECK(c->depot_cost == 112);
    CHECK(c->depot[2] == 0);
    CHECK(rich->used == USE_ACTIVE);
    CHECK(mid->used == USE_ACTIVE);

    c->player.bank = 0; /* nothing in the bank at all: the next cheapest too, and the rest still not enough */
    c->depot_cost = 0;
    Depot(c).pay_rent();
    CHECK(mid->used == USE_EMPTY);
    CHECK(c->depot_sold == 2);
    CHECK(c->player.bank == 8000 - 101);
}

TEST_CASE("depot: of two items worth the same the first in the depot is sold; with nothing to sell nothing happens")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Item first = carry_item(c, Carried::pack, 0, {.value = 3200});
    Item second = carry_item(c, Carried::pack, 1, {.value = 3200});

    Depot(c).add(first);
    Depot(c).add(second);
    c->player.bank = 0;
    Depot(c).pay_rent();
    CHECK(first->used == USE_EMPTY);
    CHECK(second->used == USE_ACTIVE);
    CHECK(c->player.bank == 1600 - 3);

    Character poor = make_player({.name = "Poor", .x = ARENA_X, .y = ARENA_Y + 4});

    poor->player.bank = 0;
    Depot(poor).pay_rent(); /* no rent, nothing owed */
    CHECK(poor->player.bank == 0);
    CHECK(poor->depot_cost == 0);
}

TEST_CASE("depot: its slots are the owner's alone, at a bank or as a god, within the 62")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Character other = make_player({.name = "Other", .x = ARENA_X + 2, .y = ARENA_Y});
    Item it = carry_item(c, Carried::pack, 0);

    Depot(c).add(it);
    CHECK(Depot(c).item_at(c, 0).nr() == 0); /* not at a bank */
    in_a_bank(c);
    CHECK(Depot(c).item_at(c, 0).nr() == it.nr());
    CHECK(Depot(c).item_at(c, 1).nr() == 0);
    CHECK(Depot(c).item_at(c, -1).nr() == 0);
    CHECK(Depot(c).item_at(c, MAXDEPOT).nr() == 0);
    CHECK(Depot(c).item_at(other, 0).nr() == 0); /* somebody else's depot */
    in_a_bank(other);
    CHECK(Depot(c).item_at(other, 0).nr() == 0);

    Tile::at(c->x, c->y)->flags &= ~(unsigned long long)MF_BANK;
    c->flags |= CF_GOD; /* a god needs no bank */
    CHECK(Depot(c).item_at(c, 0).nr() == it.nr());
}

TEST_CASE("depot: it cannot be used outside a bank, by another, or at a slot that does not exist")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Character other = make_player({.name = "Other", .x = ARENA_X + 2, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);
    Item it = carry_item(c, Carried::pack, 0);

    ear.attach(c.nr());
    Depot(c).add(it);
    Depot(c).use(c, 0);
    CHECK(has(all_told(ear), "You cannot access your depot outside a bank."));
    CHECK(c->depot[0] == (unsigned)it.nr());

    in_a_bank(c);
    in_a_bank(other);
    Depot(c).use(other, 0); /* another's: nothing, not even a word */
    Depot(c).use(c, -1);
    Depot(c).use(c, 2 * MAXDEPOT);
    Depot(Character()).use(c, 0);
    CHECK(all_told(ear).empty());
    CHECK(c->depot[0] == (unsigned)it.nr());
    CHECK(c->item[0] == (unsigned)it.nr()); /* (the test left it in the backpack too) */
}

TEST_CASE("depot: what is in the hand is deposited with its rent told; money, a lag scroll and a bank-refused item are "
          "not")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Listener ear(MAXPLAYER - 1);

    ear.attach(c.nr());
    in_a_bank(c);

    c.hand().hold_money(100);
    Depot(c).use(c, 5);
    CHECK(has(all_told(ear), "Use #deposit to put money in the bank!"));
    CHECK(c.hand().money() == 100);

    Item scroll = carry_item(c, Carried::hand);

    scroll->temp = IT_LAGSCROLL;
    Depot(c).use(c, 5);
    CHECK(has(all_told(ear), "You are not allowed to do that!"));
    CHECK(c.hand().holds(scroll));

    Item nodepot = carry_item(c, Carried::hand, 0, {.flags = IF_TAKE | IF_NODEPOT});

    Depot(c).use(c, 5);
    CHECK(has(all_told(ear), "You are not allowed to do that!"));
    CHECK(c.hand().holds(nodepot));

    Item gem = carry_item(c, Carried::hand, 0, {.name = "gem", .value = 16000});

    Depot(c).use(c, 5); /* the slot asked for is not looked at when depositing */
    CHECK(c.hand().empty());
    CHECK(c->depot[0] == (unsigned)gem.nr());
    CHECK(has(all_told(ear), "You deposited gem. The rent is 0G 11S per Astonian day or 1G 98S per Earth day."));
}

TEST_CASE("depot: a deposit into a full depot is silently not made")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Listener ear(MAXPLAYER - 1);

    ear.attach(c.nr());
    in_a_bank(c);
    for (int slot = 0; slot < MAXDEPOT; slot++) {
        Depot(c).add(carry_item(c, Carried::pack, 0));
    }
    Item more = carry_item(c, Carried::hand);

    Depot(c).use(c, 0);
    CHECK(c.hand().holds(more));
    CHECK(all_told(ear).empty());
}

TEST_CASE("depot: with an empty hand a slot is taken into the backpack, or looked at, or refused when the backpack is "
          "full")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Listener ear(MAXPLAYER - 1);
    Item it = carry_item(c, Carried::pack, 0, {.name = "ruby"});

    ear.attach(c.nr());
    in_a_bank(c);
    copy_text(it->description, "A red gem.");
    Depot(c).add(it);
    c->item[0] = 0;

    Depot(c).use(c, MAXDEPOT + 0); /* look */
    CHECK(has(all_told(ear), "ruby:"));
    CHECK(c->depot[0] == (unsigned)it.nr());
    Depot(c).use(c, MAXDEPOT + 3); /* nothing there */
    CHECK(all_told(ear).empty());

    Depot(c).use(c, 3); /* an empty slot */
    CHECK(all_told(ear).empty());

    for (int slot = 0; slot < MAXINV; slot++) {
        carry_item(c, Carried::pack, slot);
    }
    Depot(c).use(c, 0);
    CHECK(has(all_told(ear), "You cannot take the ruby because your inventory is full."));
    CHECK(c->depot[0] == (unsigned)it.nr());

    c->item[9] = 0;
    Depot(c).use(c, 0);
    CHECK(has(all_told(ear), "You took the ruby from your depot."));
    CHECK(c->depot[0] == 0);
    CHECK(c->item[9] == (unsigned)it.nr());
}

TEST_CASE("depot: the window shows the owner's depot with the rent of each item, and only at a bank")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Listener ear(MAXPLAYER - 1);
    Item it = carry_item(c, Carried::pack, 0, {.value = 3200, .sprite = 77});

    ear.attach(c.nr());
    Depot(c).add(it);
    Depot(c).show(c);
    const std::vector<merc_Envelope> outside = messages(ear);

    REQUIRE(outside.size() == 1); /* a word, no window */
    CHECK(outside[0].which_body == merc_Envelope_log_tag);
    CHECK(has(outside[0].body.log.text, "You cannot access your depot outside a bank."));

    in_a_bank(c);
    c.hand().hold(carry_item(c, Carried::hand, 0, {.value = 16000}));
    Depot(c).show(c);

    bool saw_look = false, saw_slots = false;
    std::map<unsigned, merc_LookSlot> slots; /* the window arrives in pieces, each with the number of its first slot */

    for (const merc_Envelope &e : messages(ear)) {
        if (e.which_body == merc_Envelope_look_at_tag) {
            saw_look = true;
            CHECK(e.body.look_at.depot);
            CHECK(e.body.look_at.pl_price == (unsigned)(TICKS * 11)); /* what the held item would cost */
        } else if (e.which_body == merc_Envelope_look_slots_tag) {
            saw_slots = true;
            for (unsigned k = 0; k < e.body.look_slots.slot_count; k++) {
                slots[e.body.look_slots.first + k] = e.body.look_slots.slot[k];
            }
        }
    }
    CHECK(saw_look);
    CHECK(saw_slots);
    CHECK(slots.size() == (size_t)MAXDEPOT);
    CHECK(slots[0].sprite == 77u);
    CHECK(slots[0].price == (unsigned)(TICKS * 3));
    CHECK(slots[1].sprite == 0u);

    Character other = make_player({.name = "Other", .x = ARENA_X + 2, .y = ARENA_Y});
    Listener other_ear(MAXPLAYER - 2);

    other_ear.attach(other.nr());
    messages(ear);
    messages(other_ear);
    in_a_bank(other);
    Depot(c).show(other); /* not his */
    CHECK(messages(other_ear).empty());
    CHECK(messages(ear).empty());
    Depot(other).show(other); /* his own */
    CHECK_FALSE(messages(other_ear).empty());
}

TEST_CASE("the bank: #deposit and #withdraw move money between the purse and the account, only in a bank and only what "
          "there is")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Listener ear(MAXPLAYER - 1);

    ear.attach(c.nr());
    c->gold = 10000;
    c->player.bank = 500;

    say_as(c, "#deposit 1 0");
    CHECK(has(all_told(ear), "Sorry, deposit works only in banks."));
    say_as(c, "#withdraw 1 0");
    CHECK(has(all_told(ear), "Sorry, withdraw works only in banks."));
    CHECK(c->gold == 10000);

    in_a_bank(c);
    say_as(c, "#deposit 12 34");
    CHECK(c->gold == 10000 - 1234);
    CHECK(c->player.bank == 500 + 1234);
    CHECK(has(all_told(ear), "You deposited 12G 34S; your new balance is 17G 34S."));

    say_as(c, "#withdraw 5 5");
    CHECK(c->gold == 10000 - 1234 + 505);
    CHECK(c->player.bank == 500 + 1234 - 505);
    CHECK(has(all_told(ear), "You withdraw 5G 5S; your new balance is 12G 29S."));

    say_as(c, "#withdraw 0 150"); /* silver past 99 counts */
    CHECK(c->player.bank == 500 + 1234 - 505 - 150);

    /* everything there is is allowed, one more is not */
    c->gold = 300;
    say_as(c, "#deposit 3 0");
    CHECK(c->gold == 0);
    say_as(c, "#deposit 0 1");
    CHECK(has(all_told(ear), "Sorry, you don't have that much money."));
    CHECK(c->gold == 0);
    const int bank = c->player.bank;

    say_as(c, ("#withdraw 0 " + std::to_string(bank + 1)).c_str());
    CHECK(has(all_told(ear), "Sorry, you don't have that much money in the bank."));
    CHECK(c->player.bank == bank);

    say_as(c, "#deposit 30000000 0"); /* so many gold it wraps to a negative amount of silver */
    CHECK(has(all_told(ear), "If you want to withdraw money, then say so!"));
    say_as(c, "#withdraw 30000000 0");
    CHECK(has(all_told(ear), "If you want to deposit money, then say so!"));
    CHECK(c->player.bank == bank);
}

TEST_CASE("the bank: #balance tells the account, the rent per day, and once what the bank sold or took")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Listener ear(MAXPLAYER - 1);

    ear.attach(c.nr());
    c->player.bank = 1234;
    say_as(c, "#balance");
    CHECK(has(all_told(ear), "Sorry, balance works only in banks."));

    in_a_bank(c);
    say_as(c, "#balance");
    std::string said = all_told(ear);

    CHECK(has(said, "Your balance is 12G 34S."));
    CHECK_FALSE(has(said, "The rent for your depot"));

    Depot(c).add(carry_item(c, Carried::pack, 0, {.value = 16000})); /* rent 11 */
    c->depot_sold = 2;
    c->depot_cost = 456;
    say_as(c, "#balance");
    said = all_told(ear);
    CHECK(has(said, "The rent for your depot is 0G 11S per Astonian day or 1G 98S per Earth day."));
    CHECK(has(said, "The bank sold 2 items from your depot to cover the costs."));
    CHECK(has(said, "4G 56S were deducted from your bank account as rent for your depot."));
    CHECK(c->depot_sold == 0);
    CHECK(c->depot_cost == 0);
    say_as(c, "#balance"); /* told once */
    said = all_told(ear);
    CHECK_FALSE(has(said, "The bank sold"));
    CHECK_FALSE(has(said, "were deducted"));
}

TEST_CASE("the bank: #depot says what the depot is and shows it")
{
    BlankWorld w;
    Character c = make_player({.name = "Saver"});
    Listener ear(MAXPLAYER - 1);

    ear.attach(c.nr());
    in_a_bank(c);
    say_as(c, "#depot");
    CHECK(has(all_told(ear), "This is your bank depot. You can store up to 62 items here."));
}

namespace {

/* a viewer and a target next to each other, the viewer with an ear */
struct Gaze {
    Character viewer, target;
    Listener ear{MAXPLAYER - 1}, target_ear{MAXPLAYER - 2};

    explicit Gaze(bool target_is_player = true)
    {
        viewer = make_player({.name = "Viewer", .x = ARENA_X, .y = ARENA_Y});
        target = target_is_player ? make_player({.name = "Target", .x = ARENA_X + 1, .y = ARENA_Y})
                                  : make_npc({.name = "Target", .x = ARENA_X + 1, .y = ARENA_Y});
        ear.attach(viewer.nr());
        if (target_is_player) {
            target_ear.attach(target.nr());
        }
    }
};

} // namespace

TEST_CASE("looking at an item: one in the backpack or worn is always seen, one on the ground only when it can be seen")
{
    BlankWorld w;
    Character c = make_player({.name = "Viewer"});
    Listener ear(MAXPLAYER - 1);
    Item near = make_item({.name = "near", .x = ARENA_X + 2, .y = ARENA_Y});
    Item far = make_item({.name = "far", .x = ARENA_X + 60, .y = ARENA_Y});
    Item packed = carry_item(c, Carried::pack, 3, {.name = "packed"});
    Item worn = carry_item(c, Carried::worn, WN_HEAD, {.name = "hat"});

    ear.attach(c.nr());
    copy_text(near->description, "It is near.");
    copy_text(far->description, "It is far.");
    copy_text(packed->description, "It is packed.");
    copy_text(worn->description, "It is worn.");
    c.look_at(near);
    c.look_at(far);
    c.look_at(packed);
    c.look_at(worn);

    const std::string said = all_told(ear);

    CHECK(has(said, "It is near."));
    CHECK_FALSE(has(said, "It is far."));
    CHECK(has(said, "It is packed."));
    CHECK(has(said, "It is worn."));
}

TEST_CASE("looking at an item: its condition is told when it can age or break, in the words of its state")
{
    BlankWorld w;
    Character c = make_player({.name = "Viewer"});
    Listener ear(MAXPLAYER - 1);
    Item it = carry_item(c, Carried::pack, 0, {.name = "cloak"});
    const char *states[] = {"It's in perfect condition.", "It's showing signs of age.", "It's fairly old.",
                            "It is old.", "It is very old and battered."};

    ear.attach(c.nr());
    for (int state = 0; state < 5; state++) {
        it->damage_state = (decltype(it->damage_state))state;
        it->max_damage = 0;
        it->max_age[0] = it->max_age[1] = 0;
        told(ear);
        c.look_at(it);
        CHECK_FALSE(has(all_told(ear), states[state])); /* nothing wears out: no word on it */

        it->max_damage = 100; /* breaks */
        c.look_at(it);
        CHECK(has(all_told(ear), states[state]));

        it->max_damage = 0;
        it->max_age[0] = 100; /* ages, while inactive */
        c.look_at(it);
        CHECK(has(all_told(ear), states[state]));

        it->max_age[0] = 0;
        it->max_age[1] = 100; /* ages only when active: not told while it is not */
        c.look_at(it);
        CHECK_FALSE(has(all_told(ear), states[state]));
        it->active = 5;
        c.look_at(it);
        CHECK(has(all_told(ear), states[state]));
        it->active = 0;
    }
    it->damage_state = 9; /* no such state: no word */
    it->max_damage = 100;
    c.look_at(it);
    CHECK(told(ear).size() == 1); /* the description alone */
}

TEST_CASE("looking at an item: a god sees its identity and age, others do not")
{
    BlankWorld w;
    Character c = make_player({.name = "Viewer"});
    Listener ear(MAXPLAYER - 1);
    Item it = carry_item(c, Carried::pack, 0, {.name = "cloak", .value = 1234});

    ear.attach(c.nr());
    c.look_at(it);
    std::string said = all_told(ear);

    CHECK_FALSE(has(said, "ID="));

    c->flags |= CF_GOD;
    c.look_at(it);
    said = all_told(ear);
    CHECK(has(said, ("ID=" + std::to_string(it.nr())).c_str()));
    CHECK(has(said, "Value: 12G 34S."));
    CHECK(has(said, "max_age="));
    CHECK(has(said, "max_damage="));
}

TEST_CASE("looking at an item while holding another: the weapon and the armor are compared, better, worse or alike")
{
    BlankWorld w;
    Character c = make_player({.name = "Viewer"});
    Listener ear(MAXPLAYER - 1);
    Item it = carry_item(c, Carried::pack, 0, {.name = "looked"});
    Item held = carry_item(c, Carried::hand, 0, {.name = "held"});

    ear.attach(c.nr());
    struct Row {
        int weapon_it, weapon_held, armor_it, armor_held;
        const char *weapon, *armor;
    };
    const Row rows[] = {
            {5, 3, 5, 3, "A looked is the better weapon.", "A looked is the better armor."},
            {3, 5, 3, 5, "A held is the better weapon.", "A held is the better armor."},
            {4, 4, 4, 4, "No difference as a weapon.", "No difference as armor."},
    };

    for (const Row &r : rows) {
        it->weapon[0] = (decltype(it->weapon[0]))r.weapon_it;
        held->weapon[0] = (decltype(held->weapon[0]))r.weapon_held;
        it->armor[0] = (decltype(it->armor[0]))r.armor_it;
        held->armor[0] = (decltype(held->armor[0]))r.armor_held;
        c.look_at(it);
        const std::string said = all_told(ear);

        CHECK(has(said, "You compare it with a held:"));
        CHECK(has(said, r.weapon));
        CHECK(has(said, r.armor));
    }

    c.hand().hold_money(5); /* money in the hand is nothing to compare with */
    c.look_at(it);
    CHECK_FALSE(has(all_told(ear), "You compare"));
}

TEST_CASE("looking at an item: an identified one tells its numbers when nothing is held, an unidentified one does not")
{
    BlankWorld w;
    Character c = make_player({.name = "Viewer"});
    Listener ear(MAXPLAYER - 1);
    Item it = carry_item(c, Carried::pack, 0, {.name = "ring"});

    ear.attach(c.nr());
    it->hp[IB_WORN] = 7;
    it->attrib[AT_STREN][IB_REQUIRED] = 12;
    c.look_at(it);
    CHECK_FALSE(has(all_told(ear), "Stat "));

    it->flags |= IF_IDENTIFIED;
    c.look_at(it);
    std::string said = all_told(ear);

    CHECK(has(said, "Stat         Mod0 Mod1 Min"));
    CHECK(has(said, "Hitpoints"));
    CHECK(has(said, "Strength"));

    carry_item(c, Carried::hand); /* holding something: compared instead */
    c.look_at(it);
    said = all_told(ear);
    CHECK_FALSE(has(said, "Stat "));
    CHECK(has(said, "You compare it with"));
}

TEST_CASE(
        "looking at an explorer's pole: a viewer too early in his career is warned, below half and below seven tenths")
{
    BlankWorld w;
    Character c = make_player({.name = "Explorer"});
    Listener ear(MAXPLAYER - 1);
    Item pole = carry_item(c, Carried::pack, 0, {.name = "pole", .driver = IDR_EXPLORERPOINT});
    struct Row {
        int points;
        const char *words;
    };
    /* the pole is worth 999: a tenth of the viewer's points against it, in percent */
    const Row rows[] = {
            {0, "too early in your career"},
            {4990, "too early in your career"},
            {5000, "a bit early in your career"},
            {6990, "a bit early in your career"},
            {7000, nullptr},
            {900000, nullptr},
    };

    ear.attach(c.nr());
    pole->data[IDD_EXPLORE_EXP] = 999;
    for (const Row &r : rows) {
        c->points_tot = r.points;
        told(ear);
        c.look_at(pole);
        const std::string said = all_told(ear);

        INFO("points ", r.points);
        CHECK(has(said, "too early in your career") == (r.words && has(r.words, "too early")));
        CHECK(has(said, "a bit early in your career") == (r.words && has(r.words, "a bit")));
    }
}

TEST_CASE("looking at a character: his own description, or that he is seen; nothing for one who cannot be seen")
{
    BlankWorld w;
    Gaze g;
    Character far = make_player({.name = "Faraway", .x = ARENA_X + 60, .y = ARENA_Y});

    copy_text(g.target->description, "A tall mercenary.");
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK(has(all_told(g.ear), "A tall mercenary."));

    g.target->description[0] = 0;
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK(has(all_told(g.ear), "You see Target."));

    g.viewer.look_at(far, 0, 0, 0);
    CHECK(told(g.ear).empty());
    g.viewer.look_at(far, 1, 0, 0); /* a god's look needs no sight */
    CHECK_FALSE(told(g.ear).empty());
    g.viewer.look_at(Character(), 0, 0, 0);
    CHECK(told(g.ear).empty());
}

TEST_CASE("looking at a character: the one looked at is told, unless it is a god's look, himself, a hidden or silenced "
          "viewer")
{
    BlankWorld w;
    Gaze g;

    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK(has(all_told(g.target_ear), "Viewer looks at you."));

    g.viewer.look_at(g.target, 1, 0, 0);
    CHECK_FALSE(has(all_told(g.target_ear), "looks at you"));

    g.viewer.look_at(g.viewer, 0, 0, 0);
    CHECK_FALSE(has(all_told(g.target_ear), "looks at you"));

    g.viewer->flags |= CF_INVISIBLE;
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK_FALSE(has(all_told(g.target_ear), "looks at you"));
    g.viewer->flags &= ~(unsigned long long)CF_INVISIBLE;

    g.viewer->flags |= CF_SHUTUP;
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK_FALSE(has(all_told(g.target_ear), "looks at you"));
    g.viewer->flags &= ~(unsigned long long)CF_SHUTUP;

    g.viewer.look_at(g.target, 0, 1, 0); /* an automatic look says nothing at all */
    CHECK(told(g.ear).size() > 0);       /* (the earlier looks) */
    told(g.ear);
    g.viewer.look_at(g.target, 0, 1, 0);
    CHECK(told(g.ear).empty());
    CHECK_FALSE(has(all_told(g.target_ear), "looks at you"));
}

TEST_CASE("looking at a character: an NPC is described but never told of the look, and a player who is away says so")
{
    BlankWorld w;
    Gaze g(false);

    copy_text(g.target->description, "A rat.");
    g.viewer.look_at(g.target, 0, 0, 0);
    const std::string rat = all_told(g.ear);

    CHECK(has(rat, "A rat."));
    CHECK_FALSE(has(rat, "away from keyboard"));

    Character other = make_player({.name = "Sleeper", .x = ARENA_X, .y = ARENA_Y + 2});

    other->player.afk = 1;
    g.viewer.look_at(other, 0, 0, 0);
    CHECK(has(all_told(g.ear), "Sleeper is away from keyboard."));
    copy_text(other->player.afk_text, "back soon");
    g.viewer.look_at(other, 0, 0, 0);
    const std::string said = all_told(g.ear);

    CHECK(has(said, "Sleeper is away from keyboard; Message:"));
    CHECK(has(said, "\"back soon\""));
}

TEST_CASE("looking at a character: a follower of the Purple One, a Purple of Honor and his leader are named as such")
{
    BlankWorld w;
    Gaze g;

    g.target->flags |= CF_POH;
    g.target->kindred |= KIN_PURPLE;
    g.viewer.look_at(g.target, 0, 0, 0);
    std::string said = all_told(g.ear);

    CHECK(has(said, "Target is a follower of the Purple One."));
    CHECK(has(said, "Target is a Purple of Honor."));
    CHECK_FALSE(has(said, "Leader among"));
    g.target->flags |= CF_POH_LEADER;
    g.viewer.look_at(g.target, 0, 0, 0);
    said = all_told(g.ear);
    CHECK(has(said, "Target is a Leader among the Purples of Honor."));
    CHECK_FALSE(has(said, "Target is a Purple of Honor."));
}

TEST_CASE("looking at a character: his deaths, by whom and where, the times he was saved and the mark a god gave him")
{
    BlankWorld w;
    Gaze g;
    Character killer = make_npc({.name = "Ogre", .x = ARENA_X, .y = ARENA_Y + 2});

    g.target->player.deaths = 3;
    g.target->player.death_date = 300 * 7 + 41;
    g.target->player.killed_by_character = (unsigned)killer.nr();
    g.viewer.look_at(g.target, 0, 0, 0);
    std::string said = all_told(g.ear);

    CHECK(has(said, "Target died 3 times, the last time on the day 41 of the year 7, killed by Ogre "));

    g.target->player.killed_by_character = 0;
    g.target->player.killed_by_template = 0;
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK(has(all_told(g.ear), "killed by unknown causes "));

    define_char_template(77, {.name = "Wolf"});
    g.target->player.killed_by_template = 77;
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK(has(all_told(g.ear), "killed by Wolf "));

    g.target->player.times_saved = 2;
    g.target->player.imp_mark[0] = 0;
    copy_text(g.target->player.imp_mark, "Hero of the realm");
    g.viewer.look_at(g.target, 0, 0, 0);
    said = all_told(g.ear);
    CHECK(has(said, "Target was saved from death 2 times."));
    CHECK(has(said, "Hero of the realm"));

    g.target->flags |= CF_GOD; /* gods have no past worth telling */
    g.viewer.look_at(g.target, 0, 0, 0);
    said = all_told(g.ear);
    CHECK_FALSE(has(said, "died 3 times"));
    CHECK_FALSE(has(said, "saved from death"));
    CHECK(has(said, "Hero of the realm"));

    g.target->flags &= ~(unsigned long long)CF_GOD;
    g.target->player.deaths = 0;
    g.target->player.times_saved = 0;
    g.target->player.imp_mark[0] = 0;
    g.viewer.look_at(g.target, 0, 0, 0);
    said = all_told(g.ear);
    CHECK_FALSE(has(said, "died"));
    CHECK_FALSE(has(said, "saved"));
}

TEST_CASE("looking at a character: a player who looks too fast is stopped, an NPC never")
{
    BlankWorld w;
    Gaze g;
    const int count[] = {MAXSAY - CNTSAY - 1, MAXSAY - CNTSAY, MAXSAY - CNTSAY + 1, MAXSAY + 50};
    const bool stopped[] = {false, false, true, true};

    for (int k = 0; k < 4; k++) {
        g.viewer->player.say_count = count[k];
        g.target.describe_to(g.viewer, 10, 1, 0, 0);
        INFO("count ", count[k]);
        CHECK(has(all_told(g.ear), "Oops, you're a bit too fast for me!") == stopped[k]);
        CHECK(g.viewer->player.say_count == count[k] + CNTSAY);
    }

    Character npc = make_npc({.name = "Watcher", .x = ARENA_X, .y = ARENA_Y + 2});

    npc->player.say_count = MAXSAY + 50;
    g.target.describe_to(npc, 10, 1, 0, 0);
    CHECK(npc->player.say_count == MAXSAY + 50); /* never counted, never stopped */
}

TEST_CASE("looking at a character: a god, an imp or a possessor is told his number, template and place, and the lists "
          "he is on")
{
    BlankWorld w;
    Gaze g(false);

    g.target->temp = 42;
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK_FALSE(has(all_told(g.ear), "This is char"));

    g.viewer->flags |= CF_IMP;
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK(has(all_told(g.ear), ("This is char " + std::to_string(g.target.nr()) + ", created from template 42, pos " +
                                std::to_string(ARENA_X + 1) + "," + std::to_string(ARENA_Y))
                                       .c_str()));

    g.target->flags |= CF_GOLDEN | CF_BLACK;
    g.viewer.look_at(g.target, 0, 0, 0);
    std::string said = all_told(g.ear);

    CHECK(has(said, "Golden List."));
    CHECK(has(said, "Black List."));
    g.viewer.look_at(g.target, 0, 1, 0); /* not on an automatic look */
    CHECK(told(g.ear).empty());

    g.viewer->flags = (g.viewer->flags & ~(unsigned long long)CF_IMP) | CF_USURP;
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK(has(all_told(g.ear), "This is char"));
    g.viewer->flags &= ~(unsigned long long)CF_USURP;

    g.viewer->flags |= CF_GOD;
    g.target->flags |= CF_GOD; /* but not of a god */
    g.viewer.look_at(g.target, 0, 0, 0);
    CHECK_FALSE(has(all_told(g.ear), "This is char"));
}

TEST_CASE("looking at a body: only from next to it and only when looting, whoever is looking")
{
    BlankWorld w;
    Gaze g(false);

    g.target->flags |= CF_BODY;
    g.viewer.look_at(g.target, 0, 0, 0); /* a plain look at a body: nothing */
    CHECK(messages(g.ear).empty());
    g.viewer.look_at(g.target, 0, 0, 1);
    CHECK_FALSE(messages(g.ear).empty());

    g.target->flags &= ~(unsigned long long)CF_BODY;
    Character far = make_npc({.name = "Corpse", .flags = CF_BODY, .x = ARENA_X, .y = ARENA_Y + 2});

    g.viewer.look_at(far, 1, 0, 1); /* two steps off */
    CHECK(messages(g.ear).empty());
}

TEST_CASE("the look window: what is worn is shown as it is, and the numbers of one who is far away are blurred")
{
    BlankWorld w;
    Gaze g;

    carry_item(g.target, Carried::worn, WN_HEAD, {.sprite = 321});
    carry_item(g.target, Carried::worn, WN_BODY, {.sprite = 654});
    g.target->sprite = 99;
    g.target->points_tot = 4321;
    g.viewer.look_at(g.target, 0, 0, 0);

    std::vector<merc_LookAt> looks;

    for (const merc_Envelope &e : messages(g.ear)) {
        if (e.which_body == merc_Envelope_look_at_tag) {
            looks.push_back(e.body.look_at);
        }
    }
    REQUIRE(looks.size() == 1);
    const merc_LookAt &l = looks[0];

    CHECK(l.cn == (unsigned)g.target.nr());
    CHECK(std::string(l.name) == "Target");
    CHECK(l.sprite == 99u);
    CHECK(l.points == 4321u);
    CHECK_FALSE(l.extended);
    CHECK_FALSE(l.quiet);
    CHECK(l.worn_count == 14u);
    CHECK(l.worn[WN_HEAD] == 321u);
    CHECK(l.worn[WN_BODY] == 654u);
    CHECK(l.worn[WN_NECK] == 0u);
    CHECK(l.hp == (unsigned)g.target->hp[ST_TOTAL]);

    g.viewer.look_at(g.target, 0, 1, 0);
    looks.clear();
    for (const merc_Envelope &e : messages(g.ear)) {
        if (e.which_body == merc_Envelope_look_at_tag) {
            looks.push_back(e.body.look_at);
        }
    }
    REQUIRE(looks.size() == 1);
    CHECK(looks[0].quiet); /* an automatic look: sent, but nothing is shown */
}

TEST_CASE("the look window of a merchant: his wares with their prices for the viewer, and what he would pay for the "
          "held item")
{
    BlankWorld w;
    Shopping s;
    Item ware = s.stock(2, 1000);

    ware->sprite[0] = 444;
    s.shopper->skill[SK_BARTER][ST_TOTAL] = 100;
    carry_item(s.shopper, Carried::hand, 0, {.value = 800});
    s.shopper.look_at(s.keeper, 0, 0, 1);

    merc_LookAt look{};
    std::map<unsigned, merc_LookSlot> slots;

    for (const merc_Envelope &e : messages(s.ear)) {
        if (e.which_body == merc_Envelope_look_at_tag) {
            look = e.body.look_at;
        } else if (e.which_body == merc_Envelope_look_slots_tag) {
            for (unsigned k = 0; k < e.body.look_slots.slot_count; k++) {
                slots[e.body.look_slots.first + k] = e.body.look_slots.slot[k];
            }
        }
    }
    CHECK(look.extended);
    CHECK(look.pl_price == (unsigned)Shop::barter(s.shopper, 800, 0));
    CHECK(slots.size() == (size_t)MAXSHOP);
    CHECK(slots[2].sprite == 444u);
    CHECK(slots[2].price == (unsigned)Shop::barter(s.shopper, 1000, 1));
    CHECK(slots[3].sprite == 0u);
    CHECK(slots[3].price == 0u);

    s.shopper.hand().clear();
    s.shopper.look_at(s.keeper, 0, 0, 1);
    int looks = 0, wares = 0;

    for (const merc_Envelope &e : messages(s.ear)) {
        if (e.which_body == merc_Envelope_look_at_tag) {
            looks++;
            CHECK(e.body.look_at.pl_price == 0u);
        }
    }
    CHECK(looks == 1);

    s.shopper.look_at(s.keeper, 0, 1, 1); /* an automatic look sends no wares */
    looks = 0;
    for (const merc_Envelope &e : messages(s.ear)) {
        looks += e.which_body == merc_Envelope_look_at_tag;
        wares += e.which_body == merc_Envelope_look_slots_tag;
    }
    CHECK(looks == 1);
    CHECK(wares == 0);
}

TEST_CASE(
        "the look window of a body: what it wears, holds and carries, free of charge, and its gold as a pile of coins")
{
    BlankWorld w;
    Shopping s(IF_WEAPON, true);
    Item pack = s.stock(1, 100);
    carry_item(s.keeper, Carried::worn, WN_HEAD, {.sprite = 11});
    carry_item(s.keeper, Carried::hand, 0, {.sprite = 12});
    struct Row {
        int gold;
        std::optional<Picture> heap;
    };
    const Row rows[] = {{0, {}},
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

    pack->sprite[0] = 10;
    for (const Row &r : rows) {
        s.keeper->gold = r.gold;
        s.shopper.look_at(s.keeper, 0, 0, 1);

        std::map<unsigned, merc_LookSlot> slots;

        for (const merc_Envelope &e : messages(s.ear)) {
            if (e.which_body == merc_Envelope_look_slots_tag) {
                for (unsigned k = 0; k < e.body.look_slots.slot_count; k++) {
                    slots[e.body.look_slots.first + k] = e.body.look_slots.slot[k];
                }
            }
        }
        INFO("gold ", r.gold);
        CHECK(slots[1].sprite == 10u);
        CHECK(slots[1].price == 0u); /* a body's things are free */
        CHECK(slots[MAXINV + WN_HEAD].sprite == 11u);
        CHECK(slots[60].sprite == 12u);
        CHECK(slots[61].sprite == (r.heap ? (unsigned)game().sprites.number(*r.heap) : 0u));
    }
}

TEST_CASE("the gods' commands: #lookinv, #lookequip and #lookdepot list a player's things with their numbers")
{
    BlankWorld w;
    Character god = make_player({.name = "God", .flags = CF_GOD | CF_GREATERGOD, .x = ARENA_X, .y = ARENA_Y});
    Character pl = make_player({.name = "Subject", .x = ARENA_X + 2, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);
    Item a = carry_item(pl, Carried::pack, 0, {.name = "apple"});
    Item b = carry_item(pl, Carried::pack, 5, {.name = "bread"});
    Item h = carry_item(pl, Carried::worn, WN_HEAD, {.name = "helm"});
    Item d = carry_item(pl, Carried::pack, 9, {.name = "deed"});

    ear.attach(god.nr());
    pl->item[9] = 0;
    pl->depot[3] = (unsigned)d.nr();

    say_as(god, "#lookinv Subject");
    std::string said = all_told(ear);

    CHECK(has(said, "Inventory contents for : Subject"));
    CHECK(has(said, (std::to_string(a.nr()) + ": apple").c_str()));
    CHECK(has(said, (std::to_string(b.nr()) + ": bread").c_str()));
    CHECK(has(said, "Total : 2 items."));

    say_as(god, "#lookequip Subject");
    said = all_told(ear);
    CHECK(has(said, "Equipment for : Subject"));
    CHECK(has(said, (std::to_string(h.nr()) + ": helm").c_str()));
    CHECK(has(said, "Total : 1 items."));

    say_as(god, "#lookdepot Subject");
    said = all_told(ear);
    CHECK(has(said, "Depot contents for : Subject"));
    CHECK(has(said, (std::to_string(d.nr()) + ": deed").c_str()));
    CHECK(has(said, "Total : 1 items."));

    say_as(god, "#lookinv Nobody");
    CHECK(has(all_told(ear), "Bad character: Nobody!"));
    say_as(god, ("#lookinv " + std::to_string(MAXCHARS + 5)).c_str());
    CHECK(has(all_told(ear), "Bad character"));
}

TEST_CASE("the gods' commands: #steal takes an item of a player's backpack, depot or equipment into the god's own "
          "backpack")
{
    BlankWorld w;
    Character god = make_player({.name = "God", .flags = CF_GOD | CF_GREATERGOD, .x = ARENA_X, .y = ARENA_Y});
    Character pl = make_player({.name = "Subject", .x = ARENA_X + 2, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);
    Item a = carry_item(pl, Carried::pack, 4, {.name = "apple"});
    Item h = carry_item(pl, Carried::worn, WN_HEAD, {.name = "helm"});
    Item d = carry_item(pl, Carried::pack, 0, {.name = "deed"});

    ear.attach(god.nr());
    pl->item[0] = 0;
    pl->depot[7] = (unsigned)d.nr();

    say_as(god, ("#steal Subject " + std::to_string(a.nr())).c_str());
    CHECK(has(all_told(ear), "You stole apple from Subject."));
    CHECK(pl->item[4] == 0);
    CHECK(god->item[0] == (unsigned)a.nr());

    say_as(god, ("#steal Subject " + std::to_string(d.nr())).c_str());
    CHECK(pl->depot[7] == 0);
    CHECK(god->item[1] == (unsigned)d.nr());

    say_as(god, ("#steal Subject " + std::to_string(h.nr())).c_str());
    CHECK(pl->worn[WN_HEAD] == 0);
    CHECK(god->item[2] == (unsigned)h.nr());

    say_as(god, "#steal Subject 999999");
    CHECK(has(all_told(ear), "Item not found."));
    say_as(god, "#steal Nobody 5");
    CHECK(has(all_told(ear), "Bad character: Nobody!"));
    say_as(god, "#steal Subject 0");
    CHECK(all_told(ear).empty());

    Item more = carry_item(pl, Carried::pack, 8, {.name = "pear"});

    for (int slot = 0; slot < MAXINV; slot++) {
        if (!god->item[slot]) {
            carry_item(god, Carried::pack, slot);
        }
    }
    say_as(god, ("#steal Subject " + std::to_string(more.nr())).c_str());
    CHECK(has(all_told(ear), "You cannot take the pear because your inventory is full."));
    CHECK(pl->item[8] == (unsigned)more.nr());
}

TEST_CASE("wearing: a negative requirement of a skill the wearer has not at all still says he does not know how to use "
          "it")
{
    BlankWorld w;
    Character c = make_player({.name = "Wearer", .skill = 0});
    Listener ear(MAXPLAYER - 1);
    Item it = carry_item(c, Carried::hand, 0, {.placement = PL_HEAD});

    ear.attach(c.nr());
    it->skill[SK_SWORD][IB_REQUIRED] = -2; /* legacy: any requirement at all asks that the skill be learned */
    CHECK(c.swap_worn(WN_HEAD) == -1);
    CHECK(has(all_told(ear), "You don't know how to use that."));
    c->skill[SK_SWORD][ST_BARE] = 1;
    CHECK(c.swap_worn(WN_HEAD) == WN_HEAD);
}

TEST_CASE(
        "sorting: each letter puts the one with more of it first, whichever slot each is in, and ties fall to the next")
{
    BlankWorld w;
    Character c = make_player({.name = "Sorter"});
    struct Key {
        const char *letter;
        void (*better)(Item);
    };
    const Key keys[] = {
            {"w", [](Item it) { it->flags |= IF_WEAPON; }},
            {"a", [](Item it) { it->flags |= IF_ARMOR; }},
            {"p", [](Item it) { it->flags |= IF_USEDESTROY; }},
            {"h", [](Item it) { it->hp[IB_WORN] = 3; }},
            {"e", [](Item it) { it->end[IB_WORN] = 3; }},
            {"m", [](Item it) { it->mana[IB_WORN] = 3; }},
            {"v", [](Item it) { it->value = 500; }},
    };

    for (const Key &k : keys) {
        for (int swap = 0; swap < 2; swap++) {
            for (int slot = 0; slot < MAXINV; slot++) {
                c->item[slot] = 0;
            }
            Item good = carry_item(c, Carried::pack, swap ? 7 : 2, {.value = 1});
            Item bad = carry_item(c, Carried::pack, swap ? 2 : 7, {.value = 100});

            k.better(good);
            good->temp = 9;
            bad->temp = 1;
            c.sort_inventory(k.letter);
            INFO("letter ", k.letter, " swap ", swap);
            CHECK(c->item[0] == (unsigned)good.nr());
            CHECK(c->item[1] == (unsigned)bad.nr());
        }
    }

    /* both have it, or neither: the next letter, then value, then the lower template */
    for (int slot = 0; slot < MAXINV; slot++) {
        c->item[slot] = 0;
    }
    Item a = carry_item(c, Carried::pack, 0, {.flags = IF_TAKE | IF_WEAPON, .value = 10});
    Item b = carry_item(c, Carried::pack, 1, {.flags = IF_TAKE | IF_WEAPON, .value = 10});

    a->temp = 8;
    b->temp = 3;
    c.sort_inventory("wa");
    CHECK(c->item[0] == (unsigned)b.nr()); /* the lower template first */
    a->temp = 3;
    b->temp = 8;
    c.sort_inventory("wa");
    CHECK(c->item[0] == (unsigned)a.nr());
    b->value = 20;
    c.sort_inventory("wa"); /* the better value first, whatever the template */
    CHECK(c->item[0] == (unsigned)b.nr());

    /* equal hit points, endurance and mana: each letter passes it on, and the value decides */
    a->value = 50;
    b->value = 10;
    a->hp[IB_WORN] = b->hp[IB_WORN] = 2;
    a->end[IB_WORN] = b->end[IB_WORN] = 4;
    a->mana[IB_WORN] = b->mana[IB_WORN] = 6;
    c.sort_inventory("hem");
    CHECK(c->item[0] == (unsigned)a.nr());
    b->mana[IB_WORN] = 7; /* until one of them has more of the last */
    c.sort_inventory("hem");
    CHECK(c->item[0] == (unsigned)b.nr());
}

TEST_CASE("looking at an item with a look of its own: the item's kind decides what is told")
{
    BlankWorld w;
    Character c = make_player({.name = "Reader"});
    Listener ear(MAXPLAYER - 1);
    Item scroll = carry_item(c, Carried::pack, 0,
                             {.name = "scroll", .flags = IF_TAKE | IF_LOOKSPECIAL, .driver = IDR_SPELLSCROLL});

    ear.attach(c.nr());
    copy_text(scroll->description, "An old scroll.");
    SpellData(scroll).set_charges(3);
    c.look_at(scroll);
    std::string said = all_told(ear);

    CHECK(has(said, "An old scroll."));
    CHECK(has(said, "There are 3 charges left."));
    SpellData(scroll).set_charges(1);
    c.look_at(scroll);
    CHECK(has(all_told(ear), "There is 1 charge left."));
}

TEST_CASE("looking at a tombstone: someone who senses magic is told of the rare things in the grave")
{
    BlankWorld w;
    Character c = make_player({.name = "Reader"});
    Character dead = make_npc({.name = "Dead", .flags = CF_BODY, .x = ARENA_X, .y = ARENA_Y + 4});
    Listener ear(MAXPLAYER - 1);
    Item stone = carry_item(c, Carried::pack, 0, {.name = "tombstone"});
    Item weapon = carry_item(dead, Carried::worn, WN_RHAND, {.name = "relic"});

    ear.attach(c.nr());
    define_rare_weapon(280);
    weapon->temp = 280;
    stone->temp = IT_TOMBSTONE;
    TombData(stone).set_body((unsigned)dead.nr());

    c->skill[SK_SENSE][ST_TOTAL] = 0;
    c.look_at(stone);
    CHECK_FALSE(has(all_told(ear), "In the tombstone you notice"));

    c->skill[SK_SENSE][ST_TOTAL] = 250;
    c.look_at(stone);
    CHECK(has(all_told(ear), "In the tombstone you notice a rare weapon!"));

    TombData(stone).set_body(0); /* a stone with nobody under it */
    c.look_at(stone);
    CHECK_FALSE(has(all_told(ear), "In the tombstone"));
}

TEST_CASE("storing: the first free slot is slot 0 when it is free")
{
    BlankWorld w;
    Character c = make_player({.name = "Keeper"});
    Item held = carry_item(c, Carried::hand);

    CHECK(c.store_held() == 0);
    CHECK(c->item[0] == (unsigned)held.nr());
}

TEST_CASE("wearing: the first skill, number 0, can be required too")
{
    BlankWorld w;
    Character c = make_player({.name = "Wearer", .skill = 0});
    Item it = carry_item(c, Carried::hand, 0, {.placement = PL_HEAD});

    it->skill[0][IB_REQUIRED] = 5;
    CHECK(c.swap_worn(WN_HEAD) == -1);
    c->skill[0][ST_BARE] = 5;
    CHECK(c.swap_worn(WN_HEAD) == WN_HEAD);
}

TEST_CASE("giving: holy water hurts the undead as a blast does, three quarters through, and an item has a value only "
          "when it exists")
{
    BlankWorld w;
    Two t(true, false);
    Item water = carry_item(t.a, Carried::hand);
    Character twin = make_npc({.name = "Twin", .flags = CF_UNDEAD, .x = ARENA_X, .y = ARENA_Y + 4});

    water->driver = IDR_HOLYWATER;
    water->data[IDD_HOLYWATER_DAMAGE] = 40;
    t.b->flags |= CF_UNDEAD;
    t.b->a_hp = twin->a_hp = 1000000;
    t.a.give_held_to(t.b);
    twin.hurt(t.a, 40, Blow::holy);
    CHECK(t.b->a_hp == twin->a_hp);
    CHECK(t.b->a_hp < 1000000);

    Item priced = carry_item(t.a, Carried::pack, 0, {.value = 777});

    CHECK(priced.value() == 777);
    CHECK(Item(0).value() == 0);
    CHECK(Item(-5).value() == 0);
}

TEST_CASE("shop: a buyer with exactly the price in gold can buy")
{
    BlankWorld w;
    Shopping s;
    Item ware = s.stock(0, 1000);

    s.shopper->skill[SK_BARTER][ST_TOTAL] = 100;
    s.shopper->gold = Shop::barter(s.shopper, 1000, 1);
    s.trade(0);
    CHECK(s.shopper->gold == 0);
    CHECK(ware->carried == (unsigned)s.shopper.nr());
}

TEST_CASE("looting: what is taken from a body costs nothing, whatever it is worth")
{
    BlankWorld w;
    Shopping b(IF_WEAPON, true);
    Item loot = carry_item(b.keeper, Carried::pack, 3, {.name = "gem", .value = 5000});

    b.shopper->gold = 0;
    b.trade(3);
    CHECK(b.shopper->gold == 0);
    CHECK(loot->carried == (unsigned)b.shopper.nr());
    CHECK(has(all_told(b.ear), "You took a gem."));
}

TEST_CASE("looting: an empty worn slot of a body gives nothing and tells nothing")
{
    BlankWorld w;
    Shopping s(IF_WEAPON, true);

    for (int slot : {WN_HEAD, WN_BODY, MAXWORN - 1}) {
        s.trade(MAXINV + slot);
        s.trade(62 + MAXINV + slot);
    }
    s.trade(60);
    s.trade(62 + 60);
    CHECK_FALSE(has(all_told(s.ear), "You took"));
    CHECK(backpack_count(s.shopper) == 0);
}

TEST_CASE("shop slots: slot 0 is the first of the backpack, and the slot after the backpack is no item of a merchant")
{
    BlankWorld w;
    Shopping s;
    Item first = s.stock(0, 100);
    carry_item(s.keeper, Carried::worn, WN_HEAD, {.name = "helm"});

    CHECK(Shop(s.keeper).item_at(s.shopper, 0).nr() == first.nr());
    CHECK(Shop(s.keeper).item_at(s.shopper, MAXINV).nr() == 0); /* the worn slots are a body's only */
    CHECK(Shop(s.keeper).item_at(s.shopper, MAXINV - 1).nr() == 0);
}
