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
 * What hovering an item tells: the rows of the table, what each column is
 * measured against, which requirements the viewer misses (the same as
 * swap_worn refuses), and the Describe command's access rules.
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "core/server.h"
#include "net/connection.h"
#include "Common/envelope.h"
#include "app/game.h"
#include "game/items/item_info.h"

#include "client_player.h"
#include "Common/legacy_codes.h"

namespace {

constexpr int me = 1; /* the first character of a blank world */

struct Hover {
    BlankWorld w;
    ClientPlayer ann{{.name = "Ann", .attrib = 50}};
    Listener &ear = ann.ear;
    unsigned request = 0;

    Hover()
    {
        const struct {
            int temp, weapon, hands;
        } things[] = {{IT_BRONZE_SWORD, 10, 0},
                      {IT_STEEL_AXE, 25, 0},
                      {IT_ICE_TWOHANDER, 60, PL_TWOHAND},
                      {IT_HEALPOTION, 0, -1}};

        REQUIRE(ann.c.nr() == me);
        for (const auto &t : things) {
            const std::string name = "thing " + std::to_string(t.temp);

            define_item_template(t.temp, {.name = name.c_str(),
                                          .flags = IF_TAKE,
                                          .placement = (unsigned short)(t.hands < 0 ? 0 : PL_WEAPON | t.hands)});
            world.item_templates[t.temp].weapon[0] = world.item_templates[t.temp].weapon[1] = (char)t.weapon;
        }
    }
    Item make(int temp)
    {
        Item it = Item::create(temp);
        REQUIRE(it);
        it->carried = me;
        return it;
    }
    void wear(int slot, Item it)
    {
        world.chars[me].worn[slot] = it.nr();
    }
    /* everything the viewer was told, decoded, then forgotten */
    std::vector<merc_Envelope> told()
    {
        std::vector<merc_Envelope> all;
        Connection &c = ear.c;
        int p = 0;

        while (p < c.tptr) {
            int size = c.tbuf[p] == SV_PROTO ? envelope_frame_size(c.tbuf + p, c.tptr - p) : 0;
            merc_Envelope e;

            if (size <= 0) {
                break;
            }
            REQUIRE(envelope_decode(c.tbuf + p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e));
            all.push_back(e);
            p += size;
        }
        c.tptr = 0;
        c.iptr = c.optr = 0;
        return all;
    }
    /* the client asks; the ItemInfo answer (the only message) */
    merc_ItemInfo ask(merc_Describe d)
    {
        merc_Envelope e = merc_Envelope_init_zero;
        unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];

        d.request = ++request;
        e.which_body = merc_Envelope_describe_tag;
        e.body.describe = d;
        size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));
        REQUIRE(n);
        game().client_commands.run_message(ear.c, buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER);
        std::vector<merc_Envelope> all = told();
        REQUIRE(all.size() == 1);
        REQUIRE(all[0].which_body == merc_Envelope_item_info_tag);
        CHECK(all[0].body.item_info.request == request);
        return all[0].body.item_info;
    }
    merc_ItemInfo ask(int place, unsigned slot, unsigned cn = 0, bool depot = false, unsigned x = 0, unsigned y = 0)
    {
        merc_Describe d = merc_Describe_init_zero;

        d.place = (merc_Describe_Place)place;
        d.slot = slot;
        d.cn = cn;
        d.depot = depot;
        d.x = x;
        d.y = y;
        return ask(d);
    }
};

const ItemInfoRow *row(const ItemInfoData &d, const char *label)
{
    for (const ItemInfoRow &r : d.rows) {
        if (std::string(r.label) == label) {
            return &r;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("item info: a sword's rows, compared with an empty hand")
{
    Hover h;
    Item sword = h.make(IT_BRONZE_SWORD);
    ItemInfoData d = describe_item(Character(me), sword);

    REQUIRE(d.found);
    CHECK(std::string(d.name) == sword->name);
    CHECK(std::string(d.description) == sword->description);
    CHECK(d.columns == 1);
    CHECK(std::string(d.compare_with[0]) == "");
    REQUIRE(sword->weapon[0] != 0);
    const ItemInfoRow *w = row(d, "Weapon");
    REQUIRE(w);
    CHECK(w->modifier == sword->weapon[0]);
    CHECK(w->diff[0] == sword->weapon[0]);
}

TEST_CASE("item info: the difference to what is worn in the slot")
{
    Hover h;
    Item sword = h.make(IT_BRONZE_SWORD), axe = h.make(IT_STEEL_AXE);

    h.wear(WN_RHAND, axe);
    ItemInfoData d = describe_item(Character(me), sword);
    REQUIRE(d.columns == 1);
    CHECK(std::string(d.compare_with[0]) == axe->name);
    const ItemInfoRow *w = row(d, "Weapon");
    REQUIRE(w);
    CHECK(w->diff[0] == sword->weapon[0] - axe->weapon[0]);

    /* the item the viewer wears is compared with nothing */
    CHECK(describe_item(Character(me), axe).columns == 0);
}

TEST_CASE("item info: a row only the worn item has shows what taking it off costs")
{
    Hover h;
    Item plain = h.make(IT_BRONZE_SWORD), axe = h.make(IT_STEEL_AXE);

    plain->weapon[0] = plain->weapon[1] = 0;
    h.wear(WN_RHAND, axe);
    ItemInfoData d = describe_item(Character(me), plain);
    const ItemInfoRow *w = row(d, "Weapon");
    REQUIRE(w);
    CHECK(w->modifier == 0);
    CHECK(w->diff[0] == -axe->weapon[0]);
}

TEST_CASE("item info: a two-handed weapon is compared with both hands, a ring with each ring")
{
    Hover h;
    Item two = h.make(IT_ICE_TWOHANDER), a = h.make(IT_BRONZE_SWORD), b = h.make(IT_STEEL_AXE);

    h.wear(WN_RHAND, a);
    h.wear(WN_LHAND, b);
    ItemInfoData d = describe_item(Character(me), two);
    REQUIRE(d.columns == 1);
    CHECK(std::string(d.compare_with[0]) == std::string(a->name) + " + " + b->name);
    CHECK(row(d, "Weapon")->diff[0] == two->weapon[0] - a->weapon[0] - b->weapon[0]);

    Item ring = h.make(IT_BRONZE_SWORD);
    ring->placement = PL_RING;
    h.wear(WN_LRING, a);
    d = describe_item(Character(me), ring);
    REQUIRE(d.columns == 2);
    CHECK(std::string(d.compare_with[0]) == a->name);
    CHECK(std::string(d.compare_with[1]) == "");
    CHECK(row(d, "Weapon")->diff[0] == ring->weapon[0] - a->weapon[0]);
    CHECK(row(d, "Weapon")->diff[1] == ring->weapon[0]);

    Item potion = h.make(IT_HEALPOTION);
    CHECK(describe_item(Character(me), potion).columns == 0);
}

TEST_CASE("item info: a requirement is unmet exactly when swap_worn refuses it")
{
    Hover h;
    struct character &c = world.chars[me];
    int base = c.attrib[AT_STREN][ST_BARE];

    for (int need : {base, base + 1}) {
        Item sword = h.make(IT_BRONZE_SWORD);

        sword->attrib[AT_STREN][IB_REQUIRED] = (char)need;
        sword->min_rank = 0;
        c.worn[WN_RHAND] = 0;
        Character(me).hand().hold(sword);
        ItemInfoData d = describe_item(Character(me), sword);
        const ItemInfoRow *r = row(d, attrib_name[AT_STREN]);
        REQUIRE(r);
        CHECK(r->required == need);
        CHECK(r->unmet == (need > base));
        CHECK(r->unmet == (Character(me).swap_worn(WN_RHAND) == -1));
        Character(me).hand().clear();
    }

    Item rank = h.make(IT_BRONZE_SWORD);
    for (int need : {max(1, Character(me).rank()), Character(me).rank() + 1}) { /* 0 means no requirement */
        rank->min_rank = (char)need;
        ItemInfoData d = describe_item(Character(me), rank); /* the row points into it */
        const ItemInfoRow *r = row(d, "Min. Rank");
        REQUIRE(r);
        CHECK(r->required == need);
        CHECK(r->unmet == (need > Character(me).rank()));
    }
}

TEST_CASE("item info: the condition is told only for an item that ages")
{
    Hover h;
    Item it = h.make(IT_BRONZE_SWORD);

    it->max_age[0] = it->max_age[1] = it->max_damage = 0;
    CHECK(std::string(describe_item(Character(me), it).condition) == "");
    it->max_damage = 100;
    it->damage_state = 2;
    CHECK(std::string(describe_item(Character(me), it).condition) == "It's fairly old.");
    CHECK(std::string(damage_text(0)) == "It's in perfect condition.");
    CHECK(std::string(damage_text(4)) == "It is very old and battered.");
    CHECK(std::string(damage_text(5)) == "");
}

TEST_CASE("item info: the Describe command answers for the backpack and what is worn, and says nothing in the chat")
{
    Hover h;
    struct character &c = world.chars[me];
    Item sword = h.make(IT_BRONZE_SWORD), axe = h.make(IT_STEEL_AXE);
    struct item before = sword.rec();

    c.item[3] = sword.nr();
    h.wear(WN_RHAND, axe);

    merc_ItemInfo got = h.ask(merc_Describe_Place_BACKPACK, 3);
    CHECK(got.found);
    CHECK(std::string(got.name) == sword->name);
    CHECK(std::string(got.description) == sword->description);
    CHECK(got.compare_with_count == 1);
    CHECK(std::string(got.compare_with[0]) == axe->name);
    REQUIRE(got.row_count >= 1);
    CHECK(got.row[0].diff_count == 1);

    got = h.ask(merc_Describe_Place_WORN, WN_RHAND);
    CHECK(got.found);
    CHECK(std::string(got.name) == axe->name);
    CHECK(got.compare_with_count == 0);

    CHECK(!h.ask(merc_Describe_Place_BACKPACK, 4).found);      /* an empty slot */
    CHECK(!h.ask(merc_Describe_Place_BACKPACK, MAXINV).found); /* off the end */
    CHECK(!h.ask(merc_Describe_Place_WORN, MAXWORN + 3).found);
    CHECK(!h.ask(merc_Describe_Place_GROUND, 0, 0, false, 0, 0).found);
    CHECK(!h.ask(merc_Describe_Place_GROUND, 0, 0, false, 5000, 5000).found);

    CHECK(memcmp(&before, &sword.rec(), sizeof(before)) == 0); /* nothing was changed */
}

TEST_CASE("item info: a client may ask 20 times in a second, the rest are dropped")
{
    Hover h;
    Item sword = h.make(IT_BRONZE_SWORD);
    merc_Envelope e = merc_Envelope_init_zero;
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];

    world.chars[me].item[0] = sword.nr();
    e.which_body = merc_Envelope_describe_tag;
    e.body.describe.place = merc_Describe_Place_BACKPACK;
    size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));
    REQUIRE(n);

    auto ask_times = [&](int times) {
        for (int k = 0; k < times; k++) {
            game().client_commands.run_message(h.ear.c, buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER);
        }
        return h.told().size();
    };
    globals()->ticker = 1000;
    CHECK(ask_times(25) == 20);
    globals()->ticker = 1000 + TICKS - 1; /* the same second */
    CHECK(ask_times(5) == 0);
    globals()->ticker = 1000 + TICKS; /* the next one */
    CHECK(ask_times(25) == 20);
}

TEST_CASE("item info: the depot answers only to its owner at a bank, a shop only to someone who sees it")
{
    Hover h;
    struct character &c = world.chars[me];
    Item stored = h.make(IT_BRONZE_SWORD);
    int m = c.x + c.y * MAPX;

    c.depot[0] = stored.nr();
    world.map[m].flags &= ~MF_BANK;
    CHECK(!h.ask(merc_Describe_Place_TRADE, 0, me, true).found);
    world.map[m].flags |= MF_BANK;
    merc_ItemInfo got = h.ask(merc_Describe_Place_TRADE, 0, me, true);
    CHECK(got.found);
    CHECK(std::string(got.name) == stored->name);
    CHECK(!h.ask(merc_Describe_Place_TRADE, 1, me, true).found);        /* an empty slot */
    CHECK(!h.ask(merc_Describe_Place_TRADE, MAXDEPOT, me, true).found); /* off the end */
    Character bob = make_player({.name = "Bob", .x = ARENA_X + 1});
    CHECK(!h.ask(merc_Describe_Place_TRADE, 0, (unsigned)bob.nr(), true).found); /* someone else's depot */

    /* a character that is neither a merchant nor a body shows nothing */
    bob->item[0] = (unsigned)stored.nr();
    CHECK(!h.ask(merc_Describe_Place_TRADE, 0, (unsigned)bob.nr(), false).found);
}
