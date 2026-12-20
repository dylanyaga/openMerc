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
 * Characterisation tests for items in hand: giving, storing and wearing,
 * sorting the inventory, shops and looting bodies, the bank depot and its
 * rent, looking at items and characters, and the gods' views of a player's
 * items. Recorded on the code before it moved into classes; see
 * test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/characters/character_rules.h"
#include "app/game.h"
#include "app/app.h"
#include "game/characters/depot.h"
#include "game/characters/shop.h"

#include "characterize.h"
#include "game/characters/do.h"

namespace {

constexpr unsigned long long ITEM_KINDS[] = {IF_WEAPON, IF_ARMOR, IF_MAGIC, IF_MISC, IF_USEDESTROY};
constexpr int PLACEMENTS[] = {PL_HEAD, PL_NECK,   PL_BODY,   PL_ARMS,  PL_BELT, PL_LEGS,
                              PL_FEET, PL_SHIELD, PL_WEAPON, PL_CLOAK, PL_RING, PL_TWOHAND};

/* a made-up item for trading and wearing: kinds, value, placement, power */
void trade_item(int in, Rng &r)
{
    craft_item(in, r, r.range(1, MAXTITEM - 1), 0);
    struct item &it = world.items[in];
    for (unsigned long long k : ITEM_KINDS) {
        if (r.next(3) == 0) {
            it.flags |= k;
        }
    }
    if (r.next(8) == 0) {
        it.flags |= IF_SHOPDESTROY;
    }
    if (r.next(10) == 0) {
        it.flags |= IF_NODEPOT;
    }
    if (r.next(10) == 0) {
        it.flags |= IF_LABYDESTROY;
    }
    if (r.next(4) == 0) {
        it.flags |= IF_IDENTIFIED;
    }
    it.value = r.next(5) == 0 ? r.range(0, 200) : r.range(0, 400000);
    it.power = r.range(0, 120);
    it.placement = 0;
    for (int p : PLACEMENTS) {
        if (r.next(4) == 0) {
            it.placement |= p;
        }
    }
    snprintf(it.reference, sizeof(it.reference), "thing %d", in);
    snprintf(it.description, sizeof(it.description), "A thing numbered %d.", in);
    it.sprite[0] = r.range(1, 30000);
}

/* drop every reference cn holds to the made-up items */
void forget_made_up(int cn)
{
    struct character &c = world.chars[cn];
    auto made = [](unsigned v) {
        return v >= (unsigned)STATS_ITEM1 && v < (unsigned)MAXITEM;
    };
    for (int n = 0; n < 40; n++) {
        if (made(c.item[n])) {
            c.item[n] = 0;
        }
    }
    for (int n = 0; n < 20; n++) {
        if (made(c.worn[n])) {
            c.worn[n] = 0;
        }
    }
    for (int n = 0; n < 62; n++) {
        if (made(c.depot[n])) {
            c.depot[n] = 0;
        }
    }
    if (made(c.citem)) {
        c.citem = 0;
    }
}

void fill_inventory(int cn, Rng &r, int base, int count)
{
    for (int n = 0; n < 40; n++) {
        world.chars[cn].item[n] = 0;
    }
    for (int n = 0; n < count && n < 40; n++) {
        int in = base + n;
        trade_item(in, r);
        world.items[in].carried = cn;
        world.chars[cn].item[n] = in;
    }
}

bool is_merchant(int cn)
{
    return (world.chars[cn].flags & CF_MERCHANT) && !(world.chars[cn].flags & CF_BODY);
}

void say(int cn, const char *text)
{
    char buf[128];
    snprintf(buf, sizeof(buf), "%s", text);
    world.chars[cn].player.say_count = 0;
    Character(cn).say(buf);
}

} // namespace

TEST_CASE("rules: giving gold and items, holy water on the undead, a full hand, the lag scroll")
{
    OpenWorld w;
    Digest d;
    Rng r(0x61fe);

    ensure_see_map();
    game().item_pool.init();
    srandom(41);
    std::vector<int> npcs = chars_where(is_npc, 200);
    std::vector<int> pl = the_players();
    REQUIRE(npcs.size() == 200);
    REQUIRE(pl.size() >= 2);
    int pa = pl[0], pb = pl[1];

    for (int in : {-5, 0, 1, MAXITEM - 1, MAXITEM, MAXITEM + 3}) {
        d.add(Item(in).may_give());
    }

    capture_stderr([&] {
        Listener la(MAXPLAYER - 1), lb(MAXPLAYER - 2);
        stand(pa, world.chars[npcs[10]].x, world.chars[npcs[10]].y);
        stand(pb, world.chars[npcs[10]].x, world.chars[npcs[10]].y);
        la.attach(pa);
        lb.attach(pb);
        for (int round = 0; round < 800; round++) {
            int giver = r.next(3) ? pa : npcs[r.next(200)];
            int taker = r.next(2) ? pb : npcs[r.next(200)];
            if (giver == taker || world.chars[giver].used != USE_ACTIVE || world.chars[taker].used != USE_ACTIVE ||
                (world.chars[taker].flags & CF_BODY)) {
                continue;
            }
            struct character &g = world.chars[giver];
            struct character &t = world.chars[taker];
            int in = STATS_ITEM1 + round % 400;
            int k = r.next(6);
            if (k == 0) {
                g.citem = 0;
            } else if (k == 1) {
                g.citem = 0x80000000 | r.range(1, 5000000);
            } else {
                trade_item(in, r);
                int what = r.next(5);
                if (what == 0) {
                    world.items[in].temp = IT_LAGSCROLL;
                } else if (what == 1) {
                    world.items[in].driver = IDR_HOLYWATER;
                    world.items[in].data[IDD_HOLYWATER_DAMAGE] = r.range(0, 3000);
                }
                world.items[in].carried = giver;
                g.citem = in;
            }
            g.misc_action = r.next(2) ? DR_IDLE : DR_GIVE;
            t.flags = (t.flags & ~CF_UNDEAD) | (r.next(3) == 0 ? CF_UNDEAD : 0);
            g.flags = (g.flags & ~CF_NOMAGIC) | (r.next(4) == 0 ? CF_NOMAGIC : 0);
            t.a_hp = r.range(500, 40000);
            if (r.next(3) == 0) {
                int in2 = STATS_ITEM1 + 400 + round % 400;
                trade_item(in2, r);
                world.items[in2].carried = taker;
                t.citem = in2;
            } else {
                t.citem = 0;
            }
            if (r.next(2)) {
                fill_inventory(taker, r, STATS_ITEM1 + 800 + (round % 20) * 40, r.next(3) ? 40 : r.range(0, 39));
            }
            t.gold = r.range(0, 100000);

            Character(giver).give_held_to(Character(taker));

            d.add(g.citem);
            d.add(t.citem);
            d.add(g.cerrno);
            d.add(g.misc_action);
            d.add(t.gold);
            d.add(t.a_hp);
            d.add((long long)t.flags);
            for (int n = 0; n < 40; n++) {
                d.add(t.item[n]);
            }
            if (in >= STATS_ITEM1) {
                d.add(world.items[in].used);
                d.add(world.items[in].carried);
            }
            la.fold(d);
            lb.fold(d);
            forget_made_up(giver);
            forget_made_up(taker);
        }
    });
    CHECK(d.h == 17276367979925368045ULL);
}

TEST_CASE("rules: storing the hand, wearing items: requirements, placement, two-handers, personal items")
{
    OpenWorld w;
    Digest d;
    Rng r(0x5a4b);

    ensure_see_map();
    game().item_pool.init();
    srandom(43);
    std::vector<int> npcs = chars_where(is_npc, 100);
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 1);
    npcs.push_back(pl[0]);

    capture_stderr([&] {
        Listener la(MAXPLAYER - 1);
        la.attach(pl[0]);
        for (int round = 0; round < 12000; round++) {
            int cn = npcs[r.next((int)npcs.size())];
            struct character &c = world.chars[cn];
            int in = STATS_ITEM1 + round % 500;
            int k = r.next(10);
            if (k == 0) {
                c.citem = 0;
            } else if (k == 1) {
                c.citem = 0x80000000 | r.range(1, 50000);
            } else {
                trade_item(in, r);
                struct item &it = world.items[in];
                /* requirements: random, or right at what cn has (and one more) */
                auto near = [&](int have, int lo, int hi) {
                    int pick = r.next(4);
                    return pick == 0 ? have : pick == 1 ? have + 1 : r.range(lo, hi);
                };
                for (int m = 0; m < 5; m++) {
                    it.attrib[m][2] = r.next(6) == 0 ? near(c.attrib[m][0], 0, 120) : 0;
                }
                for (int m = 0; m < 50; m++) {
                    if (r.next(60) == 0) {
                        it.skill[m][2] = c.skill[m][0] ? near(c.skill[m][0], 0, 100) : r.range(-3, 3);
                    } else {
                        it.skill[m][2] = 0;
                    }
                }
                it.hp[2] = r.next(8) == 0 ? near(c.hp[0], 0, 400) : 0;
                it.end[2] = r.next(8) == 0 ? near(c.end[0], 0, 400) : 0;
                it.mana[2] = r.next(8) == 0 ? near(c.mana[0], 0, 400) : 0;
                it.min_rank = r.next(6) == 0 ? r.range(0, 24) : 0;
                int drv = r.next(10);
                if (drv == 0) {
                    it.driver = IDR_PERSONAL;
                    int o = r.next(3);
                    it.data[IDD_PERSONAL_OWNER] = o == 0 ? 0 : o == 1 ? cn : cn + 1;
                    if (r.next(2)) { /* maybe too long to engrave */
                        int len = r.range(150, 199) - (int)strlen(c.name);
                        memset(it.description, 'x', len);
                        it.description[len] = 0;
                    }
                } else if (drv == 1) {
                    it.driver = IDR_SKUAWEAPON;
                } else if (drv == 2) {
                    it.driver = IDR_PURPLEWEAPON;
                } else if (drv == 3) {
                    it.driver = IDR_SEYANSWORD;
                }
                it.carried = cn;
                c.citem = in;
            }
            c.kindred = (c.kindred & ~(KIN_PURPLE | KIN_SEYAN_DU)) | (r.next(3) == 0 ? KIN_PURPLE : 0) |
                        (r.next(3) == 0 ? KIN_SEYAN_DU : 0);
            for (int hand : {WN_LHAND, WN_RHAND}) {
                if (r.next(3) == 0) {
                    int h = STATS_ITEM1 + 500 + round % 300 * 2 + (hand == WN_RHAND);
                    trade_item(h, r);
                    world.items[h].carried = cn;
                    c.worn[hand] = h;
                } else if (r.next(2)) {
                    c.worn[hand] = 0;
                }
            }
            if (r.next(3) == 0) {
                fill_inventory(cn, r, STATS_ITEM1 + 1200, r.next(2) ? 40 : r.range(0, 39));
            }
            if (r.next(4) == 0) {
                d.add(Character(cn).store_held());
            } else {
                int n = r.next(12) == 0 ? r.range(-3, 25) : r.range(0, 19);
                d.add(Character(cn).swap_worn(n));
            }
            d.add(c.citem);
            for (int n = 0; n < 20; n++) {
                d.add(c.worn[n]);
            }
            for (int n = 0; n < 40; n++) {
                d.add(c.item[n]);
            }
            if (in >= STATS_ITEM1) {
                d.add(world.items[in].data[IDD_PERSONAL_OWNER]);
                fold_bytes(d, world.items[in].description, sizeof(world.items[in].description));
            }
            la.fold(d);
            forget_made_up(cn);
        }
    });
    CHECK(d.h == 15856334361081614708ULL);
}

TEST_CASE("rules: sorting the inventory by every order, and not in build mode")
{
    OpenWorld w;
    Digest d;
    Rng r(0x5027);

    game().item_pool.init();
    std::vector<int> npcs = chars_where(is_npc, 10);
    int cn = npcs[3];
    const char *orders[] = {"",    "w",    "a",   "p",   "h",       "e",   "m",  "v",  "wa", "aw", "pv",
                            "hem", "mehw", "xyz", "vvv", "wapmhev", "q w", "vw", "va", "vp", "vh"};
    Listener la(MAXPLAYER - 1);
    la.attach(cn);
    for (int round = 0; round < 400; round++) {
        fill_inventory(cn, r, STATS_ITEM1, 40);
        for (int n = 0; n < 40; n++) {
            int in = world.chars[cn].item[n];
            if (r.next(3) == 0) {
                world.chars[cn].item[n] = 0;
                continue;
            }
            struct item &it = world.items[in];
            it.value = r.next(3) == 0 ? r.range(0, 4) * 100 : r.range(0, 100000);
            it.temp = r.range(1, 6);
            it.hp[0] = r.range(-2, 2);
            it.end[0] = r.range(-2, 2);
            it.mana[0] = r.range(-2, 2);
        }
        world.chars[cn].flags = (world.chars[cn].flags & ~CF_BUILDMODE) | (r.next(10) == 0 ? CF_BUILDMODE : 0);
        Character(cn).sort_inventory(orders[r.next((int)(sizeof(orders) / sizeof(orders[0])))]);
        for (int n = 0; n < 40; n++) {
            d.add(world.chars[cn].item[n]);
        }
        la.fold(d);
    }
    world.chars[cn].flags &= ~CF_BUILDMODE;
    forget_made_up(cn);
    CHECK(d.h == 2228230475647847045ULL);
}

TEST_CASE("rules: shops: selling, buying, barter prices, merchants' gold, a full inventory, looting bodies")
{
    OpenWorld w;
    Digest d;
    Rng r(0x5409);

    ensure_see_map();
    game().item_pool.init();
    srandom(47);
    std::vector<int> merchants = chars_where(is_merchant, 40);
    std::vector<int> npcs = chars_where(is_npc, 300);
    std::vector<int> pl = the_players();
    REQUIRE(merchants.size() >= 5);
    int pa = pl[0];

    capture_stderr([&] {
        Listener la(MAXPLAYER - 1);
        la.attach(pa);
        stand(pa, world.chars[merchants[0]].x, world.chars[merchants[0]].y);
        for (int round = 0; round < 2500; round++) {
            struct character &p = world.chars[pa];
            bool body = r.next(3) == 0;
            int co;
            if (body) {
                co = npcs[100 + r.next(200)];
                if (world.chars[co].used != USE_ACTIVE || (world.chars[co].flags & (CF_MERCHANT | CF_PLAYER))) {
                    continue;
                }
                world.chars[co].flags |= CF_BODY;
                for (int n = 0; n < 20; n++) {
                    if (r.next(3) == 0) {
                        int in = STATS_ITEM1 + 1300 + n;
                        trade_item(in, r);
                        world.items[in].carried = co;
                        world.chars[co].worn[n] = in;
                    } else {
                        world.chars[co].worn[n] = 0;
                    }
                }
                if (r.next(2)) {
                    trade_item(STATS_ITEM1 + 1290, r);
                    world.chars[co].citem = STATS_ITEM1 + 1290;
                } else {
                    world.chars[co].citem = 0;
                }
                world.chars[co].gold = r.next(2) ? r.range(0, 2000000) : 0;
                fill_inventory(co, r, STATS_ITEM1 + 1340, r.range(0, 40));
            } else {
                co = merchants[r.next((int)merchants.size())];
                world.chars[co].gold = r.next(4) == 0 ? r.range(0, 500) : r.range(0, 5000000);
            }
            if (r.next(5)) {
                move_next_to(pa, co);
            } else if (r.next(2)) {
                stand(pa, world.chars[co].x + 3, world.chars[co].y);
            }
            p.skill[SK_BARTER][ST_TOTAL] = r.range(0, 250);
            p.gold = r.next(4) == 0 ? r.range(0, 1000) : r.range(0, 10000000);
            int in = STATS_ITEM1 + round % 600;
            int k = r.next(4);
            if (k == 0) {
                trade_item(in, r);
                world.items[in].carried = pa;
                p.citem = in;
            } else if (k == 1 && r.next(4) == 0) {
                p.citem = 0x80000000 | r.range(1, 500);
            } else {
                p.citem = 0;
            }
            if (r.next(4) == 0) {
                fill_inventory(pa, r, STATS_ITEM1 + 1400, r.next(2) ? 40 : r.range(0, 39));
            }
            static const int edges[] = {-1, 0, 39, 40, 59, 60, 61, 62, 101, 102, 121, 122, 123, 124, 125};
            int nr = r.next(4) == 0    ? edges[r.next(15)]
                     : r.next(10) == 0 ? r.range(-2, 130)
                     : r.next(3) == 0  ? r.range(62, 123)
                                       : r.range(0, 61);
            int who = r.next(30) == 0 ? 0 : co;
            /* money right at the price */
            if (r.next(4) == 0 && p.citem && !(p.citem & 0x80000000)) {
                world.chars[co].gold = Shop::barter(Character(pa), Item(p.citem).value(), 0) - r.next(2);
            }
            if (r.next(4) == 0 && nr >= 0 && nr < 40 && world.chars[co].item[nr]) {
                p.gold = Shop::barter(Character(pa), Item(world.chars[co].item[nr]).value(), 1) - r.next(2);
            }

            Shop(Character(who)).trade(Character(pa), nr);

            d.add(p.gold);
            d.add(p.citem);
            d.add(world.chars[co].gold);
            for (int n = 0; n < 40; n++) {
                d.add(p.item[n]);
                d.add(world.chars[co].item[n]);
            }
            for (int n = 0; n < 20; n++) {
                d.add(world.chars[co].worn[n]);
            }
            d.add(world.chars[co].citem);
            la.fold(d);
            if (body) {
                world.chars[co].flags &= ~CF_BODY;
            }
            forget_made_up(pa);
            forget_made_up(co);
        }
    });
    for (int t = 1; t < MAXTITEM; t++) {
        d.add(world.item_templates[t].t_sold);
        d.add(world.item_templates[t].t_bought);
    }
    for (int opr = 0; opr < 3000; opr += 7) {
        for (int b = 0; b < 256; b += 3) {
            world.chars[pa].skill[SK_BARTER][ST_TOTAL] = b;
            d.add(Shop::barter(Character(pa), opr, 0));
            d.add(Shop::barter(Character(pa), opr, 1));
        }
    }
    CHECK(d.h == 14638532531191134219ULL);
}

TEST_CASE("rules: the depot: depositing, taking, looking, the rent and the bank's forced sales")
{
    OpenWorld w;
    Digest d;
    Rng r(0xde90);

    ensure_see_map();
    game().item_pool.init();
    srandom(53);
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 2);
    int pa = pl[0], pb = pl[1];
    int bank = tile_with(MF_BANK);
    REQUIRE(bank);

    capture_stderr([&] {
        Listener la(MAXPLAYER - 1);
        la.attach(pa);
        for (int round = 0; round < 3000; round++) {
            struct character &p = world.chars[pa];
            if (world.map[p.x + p.y * MAPX].ch == (unsigned)pa) {
                world.map[p.x + p.y * MAPX].ch = 0;
            }
            if (r.next(6)) {
                stand_on(pa, bank);
            } else {
                stand(pa, bank % MAPX + 30, bank / MAPX);
            }
            p.flags = (p.flags & ~CF_GOD) | (r.next(8) == 0 ? CF_GOD : 0);
            if (round % 50 == 0) {
                int fill = r.next(3); /* 0 random, 1 full, 2 all but one slot */
                int gap = r.next(2) ? 61 : r.next(62);
                for (int n = 0; n < 62; n++) {
                    if (fill == 1 || (fill == 2 && n != gap) || (fill == 0 && r.next(3))) {
                        int in = STATS_ITEM1 + 700 + n;
                        trade_item(in, r);
                        if (r.next(3) == 0) { /* the same value: which one the bank sells */
                            world.items[in].value = 1000;
                        }
                        world.items[in].carried = pa;
                        p.depot[n] = in;
                    } else {
                        p.depot[n] = 0;
                    }
                }
            }
            int in = STATS_ITEM1 + round % 600;
            int k = r.next(8);
            if (k < 4) {
                trade_item(in, r);
                if (k == 0) {
                    world.items[in].temp = IT_LAGSCROLL;
                }
                world.items[in].carried = pa;
                p.citem = in;
            } else if (k == 4) {
                p.citem = 0x80000000 | r.range(1, 900);
            } else {
                p.citem = 0;
            }
            if (r.next(4) == 0) {
                fill_inventory(pa, r, STATS_ITEM1 + 1400, r.next(2) ? 40 : r.range(0, 39));
            }
            int what = r.next(10);
            if (what < 6) {
                static const int edges[] = {-1, 0, 60, 61, 62, 122, 123, 124};
                int nr = r.next(4) == 0 ? edges[r.next(8)] : r.next(12) == 0 ? r.range(-2, 130) : r.range(0, 123);
                int co = r.next(15) == 0 ? (r.next(2) ? pb : 0) : pa;
                Depot(Character(co)).use(Character(pa), nr);
            } else if (what < 8) {
                Depot(Character(r.next(10) == 0 ? pb : pa)).show(Character(pa));
            } else {
                int b = r.next(4);
                p.player.bank = b == 0   ? r.range(0, 500)
                                : b == 1 ? Depot(Character(pa)).rent() - r.next(2)
                                         : r.range(0, 2000000);
                Depot(Character(pa)).pay_rent();
                d.add(p.player.bank);
                d.add(p.depot_cost);
                d.add(p.depot_sold);
                if (r.next(3) == 0) {
                    stand_on(pa, bank);
                    say(pa, "#balance");
                }
            }
            d.add(p.citem);
            for (int n = 0; n < 62; n++) {
                d.add(p.depot[n]);
            }
            for (int n = 0; n < 40; n++) {
                d.add(p.item[n]);
            }
            if (in >= STATS_ITEM1) {
                d.add(world.items[in].used);
            }
            la.fold(d);
            if (p.citem >= (unsigned)STATS_ITEM1 && p.citem < (unsigned)MAXITEM) {
                p.citem = 0;
            }
        }
        /* an empty depot the bank can't sell from */
        struct character &p = world.chars[pa];
        for (int n = 0; n < 62; n++) {
            p.depot[n] = 0;
        }
        p.player.bank = 0;
        Depot(Character(pa)).pay_rent();
        d.add(p.player.bank);
        if (world.map[p.x + p.y * MAPX].ch == (unsigned)pa) {
            world.map[p.x + p.y * MAPX].ch = 0;
        }
        p.depot[7] = STATS_ITEM1 + 707;
        stand_on(pa, bank);
        say(pa, "#depot");
        la.fold(d);
        forget_made_up(pa);
    });
    CHECK(d.h == 2417338478322923713ULL);
}

TEST_CASE("rules: the bank: #deposit and #withdraw, amounts at the edges, outside a bank")
{
    OpenWorld w;
    Digest d;
    Rng r(0xba9c);

    ensure_see_map();
    game().item_pool.init();
    srandom(53);
    std::vector<int> pl = the_players();
    REQUIRE(!pl.empty());
    int pa = pl[0];
    int bank = tile_with(MF_BANK);
    REQUIRE(bank);

    capture_stderr([&] {
        Listener la(MAXPLAYER - 1);
        la.attach(pa);
        for (int round = 0; round < 600; round++) {
            struct character &p = world.chars[pa];
            if (world.map[p.x + p.y * MAPX].ch == (unsigned)pa) {
                world.map[p.x + p.y * MAPX].ch = 0;
            }
            if (r.next(8)) {
                stand_on(pa, bank);
            } else {
                stand(pa, bank % MAPX + 30, bank / MAPX);
            }
            p.gold = r.next(4) ? r.range(0, 5000) : r.range(0, 2000000);
            p.player.bank = r.next(4) ? r.range(0, 5000) : r.range(0, 2000000);
            /* the amount: exactly what is there, one more, one less, zero, negative, random, huge */
            int have = r.next(2) ? (int)p.gold : (int)p.player.bank;
            int v;
            switch (r.next(7)) {
            case 0:
                v = have;
                break;
            case 1:
                v = have + 1;
                break;
            case 2:
                v = have - 1;
                break;
            case 3:
                v = 0;
                break;
            case 4:
                v = -r.range(1, 500);
                break;
            case 5:
                v = r.range(0, 6000);
                break;
            default:
                v = r.range(0, 2000000000);
                break;
            }
            int g, s;
            switch (r.next(3)) {
            case 0: /* silver only */
                g = 0;
                s = v;
                break;
            case 1: /* gold and silver */
                g = v / 100;
                s = v % 100;
                break;
            default: /* silver past 99 */
                g = v / 200;
                s = v - 100 * (v / 200);
                break;
            }
            char line[80];
            snprintf(line, sizeof(line), "#%s %d %d", r.next(2) ? "deposit" : "withdraw", g, s);
            say(pa, line);
            d.add(p.gold);
            d.add(p.player.bank);
            la.fold(d);
        }
    });
    CHECK(d.h == 15109502443806044837ULL);
}

TEST_CASE("rules: looking at items: condition, comparing, build mode, gods, tombstones, explorer poles")
{
    OpenWorld w;
    Digest d;
    Rng r(0x100c);

    ensure_see_map();
    game().item_pool.init();
    srandom(59);
    std::vector<int> pl = the_players();
    int pa = pl[0];
    std::vector<int> items = items_in_world(4000);
    std::vector<int> special; /* items with their own look text */
    for (int in = 1; in < MAXITEM && special.size() < 400; in++) {
        if (world.items[in].used == USE_ACTIVE && (world.items[in].flags & IF_LOOKSPECIAL)) {
            special.push_back(in);
        }
    }
    REQUIRE(special.size() >= 5);
    std::vector<int> npcs = chars_where(is_npc, 50);

    capture_stderr([&] {
        Listener la(MAXPLAYER - 1);
        la.attach(pa);
        stand(pa, world.chars[npcs[5]].x, world.chars[npcs[5]].y);
        for (int round = 0; round < 3000; round++) {
            struct character &p = world.chars[pa];
            int in;
            int where = r.next(4);
            int lent = -1;
            p.skill[SK_SENSE][ST_TOTAL] = r.next(2) ? 250 : 0;
            if (where == 0) { /* a world item: near, far, or lent into the inventory */
                in = r.next(3) == 0 ? special[r.next((int)special.size())] : items[r.next((int)items.size())];
                if (world.items[in].flags & IF_LOOKSPECIAL && r.next(2)) {
                    lent = r.next(40);
                    p.item[lent] = in;
                } else if (world.items[in].x && r.next(2)) {
                    stand(pa, world.items[in].x + r.range(-2, 2), world.items[in].y + r.range(-2, 2));
                }
            } else {
                in = STATS_ITEM1 + round % 300;
                trade_item(in, r);
                struct item &it = world.items[in];
                it.max_age[r.next(2)] = r.next(2) ? r.range(1, 1000) : 0;
                it.max_damage = r.next(3) == 0 ? r.range(1, 1000) : 0;
                it.damage_state = r.range(0, 5);
                it.active = r.next(3) == 0 ? r.range(1, 100) : 0;
                int kind = r.next(8);
                if (kind == 0) {
                    it.temp = IT_TOMBSTONE;
                    it.data[IDD_TOMB_BODY] = r.next(3) ? npcs[r.next(50)] : 0;
                } else if (kind == 1) {
                    it.driver = IDR_EXPLORERPOINT;
                    it.data[IDD_EXPLORE_EXP] = r.range(0, 200000);
                    int j = r.range(1, 3000);
                    int e = r.next(3);
                    if (e == 0) { /* exactly 50 percent */
                        p.points_tot = 10 * j;
                        it.data[IDD_EXPLORE_EXP] = 2 * j - 1;
                    } else if (e == 1) { /* exactly 70 percent */
                        p.points_tot = 70 * j;
                        it.data[IDD_EXPLORE_EXP] = 10 * j - 1;
                    }
                }
                if (where == 1) {
                    p.item[r.next(40)] = in;
                } else if (where == 2) {
                    p.worn[r.next(20)] = in;
                }
            }
            if (world.items[in].driver != IDR_EXPLORERPOINT || in < STATS_ITEM1) {
                p.points_tot = r.range(0, 3000000);
            }
            p.flags = (p.flags & ~(CF_GOD | CF_BUILDMODE)) | (r.next(5) == 0 ? CF_GOD : 0) |
                      (r.next(6) == 0 ? CF_BUILDMODE : 0);
            int k = r.next(4);
            if (k == 0) {
                int c2 = STATS_ITEM1 + 300 + round % 50;
                trade_item(c2, r);
                p.citem = c2;
            } else if (k == 1) {
                p.citem = 0x80000000 | 100;
            } else {
                p.citem = 0;
            }
            Character(pa).look_at(Item(in));
            la.fold(d);
            if (lent >= 0) {
                p.item[lent] = 0;
            }
            forget_made_up(pa);
        }
        world.chars[pa].flags &= ~(CF_GOD | CF_BUILDMODE);
    });
    CHECK(d.h == 12707724508048121876ULL);
}

TEST_CASE("rules: looking at characters: descriptions, deaths, away messages, merchants' wares, bodies, gods")
{
    OpenWorld w;
    Digest d;
    Rng r(0x10c4);

    ensure_see_map();
    game().item_pool.init();
    srandom(61);
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 2);
    int pa = pl[0], pb = pl[1];
    std::vector<int> npcs = chars_where(is_npc, 300);
    std::vector<int> merchants = chars_where(is_merchant, 10);

    capture_stderr([&] {
        Listener la(MAXPLAYER - 1), lb(MAXPLAYER - 2);
        la.attach(pa);
        lb.attach(pb);
        stand(pa, world.chars[npcs[5]].x, world.chars[npcs[5]].y);
        stand(pb, world.chars[npcs[5]].x, world.chars[npcs[5]].y);
        for (int round = 0; round < 2500; round++) {
            struct character &p = world.chars[pa];
            int k = r.next(5);
            int co;
            bool body = false;
            if (k == 0) {
                co = pb;
                struct character &b = world.chars[pb];
                b.player.afk = r.next(3) == 0;
                if (r.next(2)) {
                    snprintf(b.player.afk_text, sizeof(b.player.afk_text), "back in %d", round);
                } else {
                    b.player.afk_text[0] = 0;
                }
                b.kindred = (b.kindred & ~KIN_PURPLE) | (r.next(4) == 0 ? KIN_PURPLE : 0);
                b.player.deaths = r.next(2) ? r.range(1, 50) : 0;
                int kb = r.next(3);
                const int killed_by = kb == 0 ? 0 : kb == 1 ? (int)(0x10000 | npcs[r.next(300)]) : r.range(1, 500);
                b.player.killed_by_character = (killed_by & 0x10000) ? (killed_by & 0xffff) : 0;
                b.player.killed_by_template = (killed_by & 0x10000) ? 0 : killed_by;
                b.player.death_date = r.range(0, 90000);
                b.player.death_area = r.range(0, MAPX * MAPY - 1);
                b.player.times_saved = r.next(3) == 0 ? r.range(1, 9) : 0;
                b.flags = (b.flags & ~(CF_POH | CF_POH_LEADER | CF_GOD | CF_INVISIBLE)) |
                          (r.next(4) == 0 ? CF_POH : 0) | (r.next(8) == 0 ? CF_POH_LEADER : 0) |
                          (r.next(10) == 0 ? CF_GOD : 0);
                if (r.next(3) == 0) {
                    snprintf(b.player.imp_mark, sizeof(b.player.imp_mark), "motto %d", round);
                } else {
                    b.player.imp_mark[0] = 0;
                }
                if (r.next(3) == 0) {
                    move_next_to(pb, pa);
                }
            } else if (k == 1 && !merchants.empty()) {
                co = merchants[r.next((int)merchants.size())];
                if (r.next(3)) {
                    move_next_to(pa, co);
                }
            } else if (k == 2) {
                co = npcs[r.next(300)];
                if (world.chars[co].used != USE_ACTIVE || (world.chars[co].flags & CF_MERCHANT)) {
                    continue;
                }
                body = true;
                world.chars[co].flags |= CF_BODY;
                static const int golds[] = {0,    1,    9,     10,    99,     100,    999,
                                            1000, 9999, 10000, 99999, 100000, 999999, 1000000};
                world.chars[co].gold = r.next(2) ? golds[r.next(14)] : r.range(0, 3000000);
                int m = world.chars[co].x + 2 + world.chars[co].y * MAPX;
                if (r.next(3) == 0 && !world.map[m].ch && !world.map[m].to_ch && !(world.map[m].flags & MF_MOVEBLOCK)) {
                    world.map[p.x + p.y * MAPX].ch = 0; /* two steps away */
                    p.x = p.tox = m % MAPX;
                    p.y = p.toy = m / MAPX;
                    world.map[m].ch = pa;
                } else if (r.next(3)) {
                    move_next_to(pa, co);
                }
            } else {
                co = r.next(40) == 0 ? (r.next(2) ? 0 : MAXCHARS) : npcs[r.next(300)];
                if (co > 0 && co < MAXCHARS && r.next(2)) {
                    move_next_to(pa, co);
                }
            }
            if (co > 0 && co < MAXCHARS) {
                if (r.next(3) == 0) {
                    world.chars[co].a_end = r.range(0, 100) * 1000 + 500;
                }
                world.chars[co].flags =
                        (world.chars[co].flags & ~CF_INVISIBLE) | (r.next(10) == 0 && !body ? CF_INVISIBLE : 0);
            }
            p.flags = (p.flags & ~(CF_GOD | CF_IMP | CF_INVISIBLE | CF_SHUTUP)) | (r.next(6) == 0 ? CF_GOD : 0) |
                      (r.next(8) == 0 ? CF_IMP : 0) | (r.next(6) == 0 ? CF_INVISIBLE : 0) |
                      (r.next(6) == 0 ? CF_SHUTUP : 0);
            p.player.say_count = r.next(10) == 0 ? MAXSAY - CNTSAY + r.next(2) : 0;
            p.skill[SK_BARTER][ST_TOTAL] = r.range(0, 200);
            if (r.next(3) == 0) {
                int in = STATS_ITEM1 + round % 100;
                trade_item(in, r);
                p.citem = in;
            } else {
                p.citem = 0;
            }
            Character(pa).look_at(Character(co), r.next(5) == 0, r.next(4) == 0, r.next(2));
            la.fold(d);
            lb.fold(d);
            if (body) {
                world.chars[co].flags &= ~CF_BODY;
            }
            forget_made_up(pa);
        }
        world.chars[pa].flags &= ~(CF_GOD | CF_IMP | CF_INVISIBLE | CF_SHUTUP);
        world.chars[pb].flags &= ~(CF_POH | CF_POH_LEADER | CF_GOD | CF_INVISIBLE);
    });
    CHECK(d.h == 15489666268324037056ULL);
}

TEST_CASE("rules: the gods' views of a player's depot, inventory and equipment, and stealing from them")
{
    OpenWorld w;
    Digest d;
    Rng r(0x9057);

    game().item_pool.init();
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 2);
    int god = pl[0], pb = pl[1];

    capture_stderr([&] {
        Listener la(MAXPLAYER - 1);
        la.attach(god);
        unsigned long long flags = world.chars[god].flags;
        for (int round = 0; round < 400; round++) {
            world.chars[god].flags = (flags & ~(CF_GOD | CF_GREATERGOD)) |
                                     (r.next(6) ? (unsigned long long)(CF_GOD | CF_GREATERGOD) : 0ull);
            fill_inventory(pb, r, STATS_ITEM1, r.next(3) == 0 ? 40 : r.range(0, 40));
            for (int n = 0; n < 20; n++) {
                int in = STATS_ITEM1 + 40 + n;
                trade_item(in, r);
                world.chars[pb].worn[n] = r.next(2) ? in : 0;
            }
            for (int n = 0; n < 62; n++) {
                int in = STATS_ITEM1 + 60 + n;
                trade_item(in, r);
                world.chars[pb].depot[n] = r.next(2) ? in : 0;
            }
            fill_inventory(god, r, STATS_ITEM1 + 200, r.next(4) == 0 ? 40 : r.range(0, 30));
            char text[96];
            const char *cmds[] = {"lookdepot", "lookinv", "lookequip", "steal"};
            const char *cmd = cmds[r.next(4)];
            int target = r.next(8) == 0 ? (r.next(2) ? 0 : MAXCHARS + 5) : pb;
            int item = r.next(6) == 0 ? 0 : STATS_ITEM1 + r.range(0, 130);
            if (r.next(2)) { /* one pb has: carried, worn or in the depot */
                int where = r.next(3);
                unsigned v = where == 0       ? world.chars[pb].item[r.next(40)]
                             : where == 1     ? world.chars[pb].worn[r.next(20)]
                             : r.next(4) == 0 ? world.chars[pb].depot[61]
                                              : world.chars[pb].depot[r.next(62)];
                item = v ? (int)v : item;
            }
            if (r.next(6) == 0) {
                snprintf(text, sizeof(text), "#%s %s %d", cmd, world.chars[pb].name, item);
            } else {
                snprintf(text, sizeof(text), "#%s %d %d", cmd, target, item);
            }
            say(god, text);
            for (int n = 0; n < 40; n++) {
                d.add(world.chars[pb].item[n]);
                d.add(world.chars[god].item[n]);
            }
            for (int n = 0; n < 20; n++) {
                d.add(world.chars[pb].worn[n]);
            }
            for (int n = 0; n < 62; n++) {
                d.add(world.chars[pb].depot[n]);
            }
            la.fold(d);
            world.chars[god].player.say_count = 0;
        }
        world.chars[god].flags = flags;
        forget_made_up(god);
        forget_made_up(pb);
    });
    CHECK(d.h == 3751132978155102680ULL);
}

TEST_CASE("rules: a player looking too fast is stopped, an NPC never")
{
    /* looking counts like saying: CNTSAY a look, more than MAXSAY and the look is dropped */
    OpenWorld w;
    ensure_see_map();
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 2);
    const int player = pl[0], other = pl[1];
    const int npc = chars_where(is_npc, 1)[0];
    Digest d;
    capture_stderr([&] {
        Listener lp(MAXPLAYER - 1), ln(MAXPLAYER - 2);
        lp.attach(player);
        ln.attach(npc);
        for (int viewer : {player, npc}) {
            for (int count : {MAXSAY - CNTSAY - 1, MAXSAY - CNTSAY, MAXSAY - CNTSAY + 1, MAXSAY + 50}) {
                world.chars[viewer].player.say_count = count;
                Character(other).describe_to(Character(viewer), 10, 1, 0, 0);
                d.add(world.chars[viewer].player.say_count);
                lp.fold(d);
                ln.fold(d);
            }
        }
    });
    CHECK(d.h == 1851740185217690113ULL);
}

TEST_CASE("rules: looking at a corpse's hand slot describes what it holds")
{
    /* the loot window's hand slot (60, looked at as 62 + 60) fell into the
       worn-slots branch and described worn[20], which is spell[0] */
    OpenWorld w;
    game().item_pool.init();
    const int litan = 1352, corpse = 100;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    world.chars[corpse].flags |= CF_BODY;
    world.chars[corpse].x = world.chars[litan].x + 1;
    world.chars[corpse].y = world.chars[litan].y;
    world.chars[corpse].citem = Item::create(IT_HEALPOTION).nr();
    world.chars[corpse].spell[0] = Item::create(IT_MANAPOTION).nr();
    REQUIRE(v(world.chars[corpse].citem));
    REQUIRE(v(world.chars[corpse].spell[0]));

    Shop(Character(corpse)).trade(Character(litan), 62 + 60);
    std::string told = ear.text();
    CHECK(told.find(world.items[world.chars[corpse].citem].name) != std::string::npos);
    CHECK(told.find(world.items[world.chars[corpse].spell[0]].name) == std::string::npos);
}
