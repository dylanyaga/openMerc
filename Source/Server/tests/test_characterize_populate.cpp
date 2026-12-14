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
 * Characterisation test for the world jobs (populate.cpp) and the time of
 * day (global_tick.cpp): the bonus items spawned NPCs get, resetting
 * character and item templates (with live instances, graves, respawn
 * timers, items on and off the map), the per-minute reset of the respawn
 * tick, reset-all, wipe, skills, lights, remove and populate; the time of
 * day, the moon and the year, and the daily jobs (rent, the unique-item
 * luck rule). Recorded on the code before it moved into classes; see
 * test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <vector>

#include "core/server.h"
#include "core/effects.h"
#include "core/itemdrivers.h"
#include "core/ranks.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"
#include "game/effects/effect_kind.h"

namespace {

template <typename T> void fold_records(Digest &d, const Records<T> &r)
{
    fold_bytes(d, r.data(), r.count() * sizeof(T));
}

/* the whole world: every array */
void fold_world(Digest &d)
{
    fold_records(d, world.chars);
    fold_records(d, world.char_templates);
    fold_records(d, world.items);
    fold_records(d, world.item_templates);
    fold_records(d, world.map);
    fold_records(d, world.effects);
    fold_records(d, world.globals);
}

/* the respawning character templates with this many live instances (not
   bodies; -n: n or more) */
std::vector<int> respawn_templates(int instances, size_t limit)
{
    std::vector<int> count(MAXTCHARS), out;

    for (int cn = 1; cn < MAXCHARS; cn++) {
        const struct character &c = world.chars[cn];
        if (c.used == USE_ACTIVE && !(c.flags & CF_BODY) && c.temp > 0 && c.temp < MAXTCHARS) {
            count[c.temp]++;
        }
    }
    for (int n = 1; n < MAXTCHARS && out.size() < limit; n++) {
        if (world.char_templates[n].used != USE_EMPTY && (world.char_templates[n].flags & CF_RESPAWN) &&
            (instances < 0 ? count[n] >= -instances : count[n] == instances)) {
            out.push_back(n);
        }
    }
    return out;
}

int free_char_slot(void)
{
    for (int cn = MAXCHARS - 1; cn > 0; cn--) {
        if (world.chars[cn].used == USE_EMPTY) {
            return cn;
        }
    }
    FAIL("no free character slot");
    return 0;
}

int free_item_slot(void)
{
    for (int in = STATS_ITEM1; in < MAXITEM; in++) {
        if (world.items[in].used == USE_EMPTY) {
            return in;
        }
    }
    FAIL("no free item slot");
    return 0;
}

/* a made-up grave holding a body of template n */
void make_grave(int n, Rng &r)
{
    int body = free_char_slot();
    struct character &b = world.chars[body];

    memset(&b, 0, sizeof(b));
    b.used = USE_NONACTIVE;
    b.flags = CF_BODY;
    b.temp = n;
    snprintf(b.name, sizeof(b.name), "Body %d", body);

    int in = free_item_slot();
    craft_item(in, r, 170, IF_TAKE);
    world.items[in].driver = IDR_TOMB;
    world.items[in].data[IDD_TOMB_BODY] = body;
    world.items[in].x = 300;
    world.items[in].y = 300;
}

/* item templates nothing in the world was made from, turned into ones
   whose instances lie on the map and can't be taken or used, each with an
   instance on a free tile */
std::vector<int> fixed_item_templates(size_t limit, Rng &r)
{
    std::vector<int> out;
    std::vector<bool> made(MAXTITEM);
    const unsigned long long active = IF_TAKE | IF_LOOK | IF_LOOKSPECIAL | IF_USE | IF_USESPECIAL;

    for (int in = 1; in < MAXITEM; in++) {
        if (world.items[in].used != USE_EMPTY && world.items[in].temp < MAXTITEM) {
            made[world.items[in].temp] = true;
        }
    }
    int m = 200 + 200 * MAPX;
    for (int n = 2; n < MAXTITEM && out.size() < limit; n++) {
        if (world.item_templates[n].used == USE_EMPTY || made[n]) {
            continue;
        }
        world.item_templates[n].flags &= ~active;
        while (!free_tile(m)) {
            m += 3;
        }
        int in = free_item_slot();
        craft_item(in, r, n, 0);
        world.items[in].x = (short)(m % MAPX);
        world.items[in].y = (short)(m / MAPX);
        world.map[m].it = in;
        m += 3;
        out.push_back(n);
    }
    return out;
}

/* item templates with instances that can be taken, carried ones first */
std::vector<int> takeable_item_templates(size_t limit)
{
    std::vector<int> out;
    std::vector<bool> seen(MAXTITEM);

    for (int pass = 0; pass < 2; pass++) {
        for (int in = 1; in < MAXITEM && out.size() < limit; in++) {
            const struct item &it = world.items[in];
            if (it.used != USE_ACTIVE || it.temp < 2 || it.temp >= MAXTITEM || seen[it.temp]) {
                continue;
            }
            if (pass == 0 ? !it.carried : !(world.item_templates[it.temp].flags & IF_TAKE)) {
                continue;
            }
            seen[it.temp] = true;
            out.push_back(it.temp);
        }
    }
    return out;
}

void start(OpenWorld &w, int seed)
{
    (void)w;
    srandom(seed);
    game().item_pool.init();
    ensure_see_map();
}

} // namespace

TEST_CASE("characterize: populate's bonus items")
{
    OpenWorld w;
    start(w, 11);
    std::string file = (w.dir.path / "bonus.log").string();
    LogTo log(file);
    Digest d;
    int cn = first_npc();
    const int points[] = {0,       11250,   11251,    125000,   125001,   1500000,
                          1500001, 2000000, 19999999, 20000000, 20000001, 60000000};

    for (int p : points) {
        for (int round = 0; round < 500; round++) {
            world.chars[cn].points_tot = p;
            int in = game().populator.bonus_item(Character(cn)).nr();
            d.add(in);
            if (in) {
                fold_bytes(d, &world.items[in], sizeof(world.items[in]));
                world.items[in].used = USE_EMPTY;
            }
        }
        CHECK(d.h != 0);
    }
    /* the rainbow belt: every rank, and just below and above each step */
    std::vector<int> belt_points = {0, 49};
    for (int r = 0; r < RANKS - 1; r++) {
        belt_points.push_back(Ranks::start[r] - 1);
        belt_points.push_back(Ranks::start[r]);
    }
    for (int p : belt_points) {
        for (int round = 0; round < (p > 8000000 ? 400 : 25); round++) {
            world.chars[cn].points_tot = p;
            int in = game().populator.bonus_belt(Character(cn)).nr();
            d.add(in);
            if (in) {
                fold_bytes(d, &world.items[in], sizeof(world.items[in]));
                world.items[in].used = USE_EMPTY;
            }
        }
    }
    fold_log(d, file);
    CHECK(d.h == 15457884909637954742ULL);
}

TEST_CASE("rainbow belt: its skills and requirements are ones a single race can have and reach")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    const int races[] = {CT_MERCENARY_M,   CT_TEMPLAR_M,     CT_HARAKIM_M,  CT_SEYANDU_M,
                         CT_ARCHTEMPLAR_M, CT_ARCHHARAKIM_M, CT_SORCERER_M, CT_WARRIOR_M};
    const int cn = 1344;
    int belts = 0, with_warcry = 0, with_blast = 0, with_concentrate = 0, with_two_handed = 0;
    int bad_together = 0, bad_requirement = 0, bad_for_one_race = 0, warcry_and_blast = 0,
        concentrate_and_two_handed = 0;
    std::vector<int> made_for(8, 0);

    capture_stderr([&] {
        std::vector<int> points = {0, 49};
        for (int r = 0; r < RANKS - 1; r++) {
            points.push_back(Ranks::start[r]);
        }
        for (int p : points) {
            for (int round = 0; round < (p > 8000000 ? 1500 : 150); round++) {
                world.chars[cn].points_tot = p;
                int in = game().populator.bonus_belt(Character(cn)).nr();
                if (!in) {
                    continue;
                }
                belts++;
                const struct item &it = world.items[in];
                bool some_race_has_all = false, some_race_reaches_all = false, one_race_does_both = false;
                for (int k = 0; k < 8; k++) {
                    const struct character &t = world.char_templates[races[k]];
                    bool has_all = true, reaches_all = true;
                    for (int s = 0; s < MAXSKILL; s++) {
                        if (it.skill[s][IB_WORN] && !t.skill[s][ST_MAX]) {
                            has_all = false;
                        }
                        if (it.skill[s][IB_REQUIRED] > t.skill[s][ST_MAX]) {
                            reaches_all = false;
                        }
                    }
                    for (int a = 0; a < MAXATTRIB; a++) {
                        if (it.attrib[a][IB_REQUIRED] > t.attrib[a][ST_MAX]) {
                            reaches_all = false;
                        }
                    }
                    if (it.hp[IB_REQUIRED] > t.hp[ST_MAX] || it.end[IB_REQUIRED] > t.end[ST_MAX] ||
                        it.mana[IB_REQUIRED] > t.mana[ST_MAX]) {
                        reaches_all = false;
                    }
                    some_race_has_all |= has_all;
                    some_race_reaches_all |= reaches_all;
                    made_for[k] += has_all && reaches_all;
                    one_race_does_both |= has_all && reaches_all;
                }
                bad_together += !some_race_has_all;
                bad_requirement += !some_race_reaches_all;
                bad_for_one_race += !one_race_does_both;
                const bool warcry = it.skill[SK_WARCRY][IB_WORN], blast = it.skill[SK_BLAST][IB_WORN];
                const bool concentrate = it.skill[SK_CONCEN][IB_WORN], two_handed = it.skill[SK_TWOHAND][IB_WORN];
                with_warcry += warcry;
                with_blast += blast;
                with_concentrate += concentrate;
                with_two_handed += two_handed;
                warcry_and_blast += warcry && blast;
                concentrate_and_two_handed += concentrate && two_handed;
                world.items[in].used = USE_EMPTY;
            }
        }
    });
    CHECK(belts > 1000);
    CHECK(bad_together == 0);     /* some race can have every skill on the belt */
    CHECK(bad_requirement == 0);  /* and reach everything it asks */
    CHECK(bad_for_one_race == 0); /* the same race has every skill and reaches every requirement */
    CHECK(warcry_and_blast == 0); /* no race has both */
    CHECK(concentrate_and_two_handed == 0);
    /* every sort of skill turns up (Concentrate too), and some belt suits each race */
    CHECK(with_warcry > 0);
    CHECK(with_blast > 0);
    CHECK(with_concentrate > 0);
    CHECK(with_two_handed > 0);
    for (int k = 0; k < 8; k++) {
        CHECK(made_for[k] > 0);
    }
}

TEST_CASE("rainbow belt: low ranks' belts are made for the base classes, high ranks' for the advanced ones")
{
    OpenWorld w;
    srandom(9);
    const int base[] = {CT_MERCENARY_M, CT_TEMPLAR_M, CT_HARAKIM_M};
    const int advanced[] = {CT_SEYANDU_M, CT_ARCHTEMPLAR_M, CT_ARCHHARAKIM_M, CT_SORCERER_M, CT_WARRIOR_M};
    int previous = -1;
    for (int rank = 1; rank < RANKS; rank++) {
        int adv = 0, per_class[600] = {};
        const int n = 6000;
        for (int k = 0; k < n; k++) {
            int t = Populator::belt_race(rank);
            per_class[t]++;
            for (int a : advanced) {
                adv += a == t;
            }
        }
        int base_n = 0;
        for (int b : base) {
            base_n += per_class[b];
        }
        CHECK(adv + base_n == n); /* always one of the eight */
        const int expect = (5 + 90 * (rank - 1) / (RANKS - 2)) * n / 100;
        CHECK(abs(adv - expect) < n / 20); /* about 5% at rank 1 up to about 95% at the top */
        CHECK(adv >= previous - n / 20);   /* never favouring the advanced less as the rank rises */
        previous = adv;
        if (rank == 1 || rank == RANKS - 1) { /* within its group each class is about as likely as the others */
            const bool few_base = base_n < 600, few_adv = adv < 600;
            for (int b : base) {
                const bool even = abs(per_class[b] - base_n / 3) < base_n / 6 + 1;
                const bool fine = even || few_base;
                CHECK(fine);
            }
            for (int a : advanced) {
                const bool even = abs(per_class[a] - adv / 5) < adv / 10 + 1;
                const bool fine = even || few_adv;
                CHECK(fine);
            }
        }
    }
}

TEST_CASE("characterize: populate's character resets")
{
    OpenWorld w;
    start(w, 12);
    std::string file = (w.dir.path / "reset.log").string();
    LogTo log(file);
    Digest d;
    Rng r(12);

    std::vector<int> one = respawn_templates(1, 10), none = respawn_templates(0, 3);
    REQUIRE(one.size() == 10);
    REQUIRE(none.size() == 3);
    /* two with three instances: copies of the one there is */
    std::vector<int> many = {one[8], one[9]};
    one.resize(8);
    for (int n : many) {
        int cn = 0;
        for (int i = 1; i < MAXCHARS && !cn; i++) {
            if (world.chars[i].used == USE_ACTIVE && world.chars[i].temp == n && !(world.chars[i].flags & CF_BODY)) {
                cn = i;
            }
        }
        REQUIRE(cn);
        for (int copy = 0; copy < 2; copy++) {
            int c2 = free_char_slot();
            world.chars[c2] = world.chars[cn];
            world.chars[c2].x = world.chars[c2].y = 0;
            stand(c2, 400 + 5 * copy, 400 + 10 * (n % 20));
        }
    }

    /* a grave and a waiting respawn timer for some of them */
    make_grave(one[1], r);
    make_grave(none[0], r);
    fx_add_effect(FX_RESPAWNTIMER, TICKS * 10, 200, 200, one[2]);
    fx_add_effect(FX_RESPAWNTIMER, TICKS * 10, 210, 200, none[1]);
    fx_add_effect(FX_RESPAWNTIMER, TICKS * 10, 220, 200, one[3] + 1);
    /* a template that is there but not active: no new respawn timer */
    world.char_templates[one[4]].used = USE_NONACTIVE;
    /* one that doesn't respawn by itself */
    world.char_templates[one[5]].flags &= ~CF_RESPAWN;
    /* an empty one */
    int empty = 0;
    for (int n = MAXTCHARS - 1; n > 0; n--) {
        if (world.char_templates[n].used == USE_EMPTY) {
            empty = n;
            break;
        }
    }
    REQUIRE(empty);

    std::vector<int> order = {0, -1, MAXTCHARS, MAXTCHARS - 1, empty};
    order.insert(order.end(), one.begin(), one.end());
    order.insert(order.end(), none.begin(), none.end());
    order.insert(order.end(), many.begin(), many.end());
    for (int n : order) {
        game().populator.reset_char(n);
        if (n > 0 && n < MAXTCHARS) {
            d.add(world.char_templates[n].points_tot);
        }
        d.add(world.globals->effect_cnt);
    }
    fold_world(d);
    fold_log(d, file);
    CHECK(d.h == 4918220615924649052ULL);
}

TEST_CASE("characterize: populate's item resets")
{
    OpenWorld w;
    start(w, 13);
    std::string file = (w.dir.path / "items.log").string();
    LogTo log(file);
    Digest d;
    Rng r(13);

    std::vector<int> fixed = fixed_item_templates(6, r), take = takeable_item_templates(8);
    REQUIRE(fixed.size() == 6);
    REQUIRE(take.size() == 8);

    /* one fixed template blocks moving, one sight, one both */
    world.item_templates[fixed[0]].flags |= IF_MOVEBLOCK;
    world.item_templates[fixed[1]].flags |= IF_SIGHTBLOCK;
    world.item_templates[fixed[2]].flags |= IF_MOVEBLOCK | IF_SIGHTBLOCK;
    world.item_templates[fixed[2]].sprite[0] = 1234;
    /* a spell made from a takeable template stays as it is */
    int spell = free_item_slot();
    craft_item(spell, r, take[0], IF_SPELL);
    /* a template whose look made it fixed now, but the instance is carried */
    int carried = free_item_slot();
    craft_item(carried, r, fixed[3], 0);
    world.items[carried].carried = first_npc();

    std::vector<int> order = {0, 1, 2, MAXTITEM, MAXTITEM - 1};
    order.insert(order.end(), fixed.begin(), fixed.end());
    order.insert(order.end(), take.begin(), take.end());
    for (int n : order) {
        game().populator.reset_item(n);
    }
    game().populator.reset_changed_items();
    fold_world(d);
    fold_log(d, file);
    CHECK(d.h == 13948035867003179318ULL);
}

TEST_CASE("characterize: populate's tick")
{
    OpenWorld w;
    start(w, 14);
    std::string file = (w.dir.path / "tick.log").string();
    LogTo log(file);
    Digest d;
    const int minute = TICKS * 60;
    std::vector<int> one = respawn_templates(1, 4);
    REQUIRE(one.size() == 4);

    /* the tickers the per-minute reset sees: not yet, just, one short, the
       wrap-around to template 0, respawning templates, and exactly a
       minute after the last reset */
    const int tickers[] = {5,
                           minute - 1,
                           minute,
                           minute + 1,
                           2 * minute - 1,
                           2 * minute,
                           3 * minute + 7,
                           MAXTCHARS * minute,
                           MAXTCHARS * minute + minute - 1,
                           (MAXTCHARS + one[0]) * minute,
                           (2 * MAXTCHARS + one[1]) * minute + 3,
                           (3 * MAXTCHARS + one[3] - 1) * minute,
                           (3 * MAXTCHARS + one[3]) * minute,
                           (3 * MAXTCHARS + one[3]) * minute + 1};
    int k = 0;
    for (int t : tickers) {
        world.globals->ticker = t;
        if (k == 4) {
            world.globals->reset_char = one[2];
        }
        if (k == 6) {
            world.globals->reset_item = takeable_item_templates(1)[0];
        }
        if (k == 8) {
            world.globals->reset_char = 1;
            world.globals->reset_item = 1;
        }
        game().populator.tick();
        fold_records(d, world.effects);
        d.add(world.globals->reset_char);
        d.add(world.globals->reset_item);
        d.add(world.globals->effect_cnt);
        k++;
    }
    fold_world(d);
    fold_log(d, file);
    CHECK(d.h == 14834137195621642442ULL);
}

TEST_CASE("characterize: populate's reset of everything")
{
    OpenWorld w;
    start(w, 15);
    std::string file = (w.dir.path / "all.log").string();
    LogTo log(file);
    Digest d;

    /* the lab 13 gates are left alone */
    int gate = 0;
    for (int n = 2; n < MAXTITEM; n++) {
        if (world.item_templates[n].used != USE_EMPTY) {
            gate = n;
        }
    }
    world.item_templates[gate].driver = IDR_LAB13GATE1;
    game().populator.reset_all();
    fold_world(d);
    fold_log(d, file);
    CHECK(d.h == 10499147238591131103ULL);
}

TEST_CASE("characterize: populate's remove and populate")
{
    OpenWorld w;
    start(w, 16);
    std::string file = (w.dir.path / "remove.log").string();
    LogTo log(file);
    Digest d;
    Rng r(16);

    /* populate on the world as it is: most templates have an instance */
    game().populator.populate();
    fold_world(d);
    CHECK(d.h != 0);

    /* a player with things everywhere, a companion and effects that stay or go */
    int pl = the_players()[0], npc = first_npc();
    struct character &p = world.chars[pl];
    int slot[5];
    for (int &in : slot) {
        in = free_item_slot();
        craft_item(in, r, 170, IF_TAKE);
        world.items[in].carried = pl;
    }
    p.item[3] = slot[0];
    p.worn[WN_HEAD] = slot[1];
    p.spell[2] = slot[2];
    p.depot[7] = slot[3];
    p.citem = slot[4];
    p.data[CHD_COMPANION] = npc;
    p.attack_cn = npc;
    p.enemy[1] = npc;
    fx_add_effect(FX_DEATHMIST, 3, 300, 310, npc);
    fx_add_effect(FX_DEATHMIST, 3, 302, 310, pl);
    fx_add_effect(FX_TOMB, 3, 304, 310, MAXCHARS + 5);
    fx_add_effect(FX_ITEMANIM, 3, 0, 55, 0);
    fx_add_effect(FX_UNQUEUESPELL, 3, pl, 0, 0);
    fx_add_effect(FX_UNQUEUESPELL, 3, npc, 0, 0);
    int mist = fx_add_effect(FX_RESPAWNMIST, 4, 306, 310, 0);
    REQUIRE(mist);
    world.map[306 + 310 * MAPX].flags |= MF_MOVEBLOCK | MF_GFX_DEATH;
    int late = fx_add_effect(FX_RESPAWNMIST, 12, 308, 310, 0);
    REQUIRE(late);
    world.map[308 + 310 * MAPX].flags |= MF_MOVEBLOCK;

    /* item 1 a loose takeable item */
    if (world.items[1].used == USE_ACTIVE && world.map[world.items[1].x + world.items[1].y * MAPX].it == 1) {
        world.map[world.items[1].x + world.items[1].y * MAPX].it = 0;
    }
    craft_item(1, r, 170, IF_TAKE);
    world.items[1].x = 320;
    world.items[1].y = 330;
    world.map[320 + 330 * MAPX].it = 1;

    game().populator.remove();
    fold_world(d);
    CHECK(d.h != 0);
    game().populator.populate();
    fold_world(d);
    fold_log(d, file);
    CHECK(d.h == 10639144924917752708ULL);
}

TEST_CASE("characterize: populate's wipe")
{
    OpenWorld w;
    start(w, 16);
    Digest d;

    world.globals->online_per_hour[23] = 7;
    world.globals->uptime = 99;
    game().populator.wipe();
    fold_world(d);
    CHECK(d.h == 15720057519664831673ULL);
}

TEST_CASE("characterize: populate's skills and lights")
{
    OpenWorld w;
    start(w, 17);
    std::string file = (w.dir.path / "skills.log").string();
    LogTo log(file);
    Digest d;
    Rng r(17);

    /* the players' skills against their templates: missing, above the
       template's maximum, and the difficulty and maximum copied */
    for (int cn : the_players()) {
        struct character &c = world.chars[cn];
        for (int n = 0; n < 50; n++) {
            switch (n == 0 ? cn % 3 : r.next(5)) {
            case 0:
                c.skill[n][0] = 0;
                break;
            case 1:
                c.skill[n][0] = (unsigned char)r.range(0, 200);
                c.skill[n][3] = (unsigned char)r.range(1, 4);
                break;
            case 2:
                c.skill[n][1] = (unsigned char)r.range(0, 200);
                c.skill[n][2] = (unsigned char)r.range(0, 200);
                break;
            }
        }
    }
    game().populator.update_skills();
    for (int cn : the_players()) {
        fold_char(d, cn);
    }

    /* lights: scrambled, then made again from the items */
    for (int m = 0; m < MAPX * MAPY; m += 7) {
        world.map[m].light = (short)r.range(-50, 50);
        world.map[m].dlight = (unsigned char)r.next(256);
    }
    int off = 0;
    for (int in = 1; in < MAXITEM; in++) {
        struct item &it = world.items[in];
        if (it.used == USE_ACTIVE && !it.carried && (it.light[0] || it.light[1])) {
            if (off++ % 3 == 0) {
                it.active = it.active ? 0 : 1; /* the other light */
            }
        }
    }
    /* item 1 lit on the map */
    if (world.items[1].used == USE_ACTIVE && !world.items[1].carried &&
        world.map[world.items[1].x + world.items[1].y * MAPX].it == 1) {
        world.map[world.items[1].x + world.items[1].y * MAPX].it = 0;
    }
    craft_item(1, r, 170, 0);
    world.items[1].x = 330;
    world.items[1].y = 340;
    world.items[1].active = 0;
    world.items[1].light[0] = 40;
    world.map[330 + 340 * MAPX].it = 1;
    game().populator.init_lights();
    fold_records(d, world.map);
    fold_log(d, file);
    CHECK(d.h == 14729902963861076850ULL);
}

TEST_CASE("characterize: the time of day and the moon")
{
    OpenWorld w;
    start(w, 18);
    Digest d;
    const int hour = 3600;
    const int times[] = {0,
                         1,
                         6 * hour - 1,
                         6 * hour,
                         6 * hour + 1,
                         6 * hour + 1800,
                         7 * hour - 1,
                         7 * hour,
                         7 * hour + 1,
                         12 * hour,
                         22 * hour - 1,
                         22 * hour,
                         22 * hour + 1,
                         22 * hour + 2700,
                         23 * hour - 1,
                         23 * hour,
                         23 * hour + 1,
                         24 * hour - 2};
    const int days[] = {0, 1, 2, 7, 13, 14, 15, 16, 17, 27, 28, 29, 42, 43, 56, 57, 298, 299, 300, 301};

    for (int t : times) {
        for (int day : days) {
            world.globals->mdtime = t;
            world.globals->mdday = day;
            world.globals->mdyear = 5;
            world.globals->dlight = 77;
            world.globals->newmoon = 3;
            world.globals->fullmoon = 3;
            game().global_tick.tick();
            d.add(world.globals->mdtime);
            d.add(world.globals->mdday);
            d.add(world.globals->mdyear);
            d.add(world.globals->dlight);
            d.add(world.globals->newmoon);
            d.add(world.globals->fullmoon);
        }
    }
    CHECK(d.h == 3715099969277977582ULL);
}

TEST_CASE("characterize: the daily jobs")
{
    OpenWorld w;
    start(w, 19);
    std::string file = (w.dir.path / "daily.log").string();
    LogTo log(file);
    Digest d;
    Rng r(19);

    /* the players, and made-up ones like them, with luck, flags and
       none to three unique items, some of them logged out */
    std::vector<int> players = the_players();
    REQUIRE(players.size() >= 1);
    while (players.size() < 9) {
        int cn = free_char_slot();
        world.chars[cn] = world.chars[players[0]];
        struct character &c = world.chars[cn];
        memset(c.item, 0, sizeof(c.item));
        memset(c.worn, 0, sizeof(c.worn));
        memset(c.spell, 0, sizeof(c.spell));
        memset(c.depot, 0, sizeof(c.depot));
        c.citem = 0;
        c.player = 0;
        snprintf(c.name, sizeof(c.name), "Copy%d", cn);
        players.push_back(cn);
    }
    const int lucks[] = {-12, -7, -2, -1, 0, 4};
    int k = 0;
    for (int cn : players) {
        struct character &c = world.chars[cn];
        c.luck = lucks[k % 6];
        if (k % 3 == 0) {
            c.flags |= CF_SHUTUP | CF_NODESC | CF_KICKED;
        }
        c.used = (k == 3 || k == 6 || k == 8) ? USE_NONACTIVE : USE_ACTIVE;
        for (int i = 0; i < k % 3 + 1; i++) {
            int in = free_item_slot();
            craft_item(in, r, 170, IF_TAKE);
            world.items[in].value = r.range(100, 50000);
            world.items[in].carried = cn;
            c.depot[10 + i] = in;
        }
        c.data[CHD_BANK] = (k % 2) ? r.range(0, 30) : r.range(100000, 2000000);
        int uniques = k % 4;
        for (int i = 0; i < uniques; i++) {
            for (int n = 0; n < 40; n++) {
                if (!c.item[n]) {
                    int in = free_item_slot();
                    craft_item(in, r, 280 + i, IF_TAKE);
                    world.items[in].carried = cn;
                    c.item[n] = in;
                    break;
                }
            }
        }
        k++;
    }
    /* a unique item in the hand counts too */
    {
        struct character &c = world.chars[players[0]];
        int in = free_item_slot();
        craft_item(in, r, 525, IF_TAKE);
        world.items[in].carried = players[0];
        c.citem = in;
        c.luck = -3;
    }
    /* an empty slot with the player flag and an NPC: both left alone */
    int empty = free_char_slot();
    world.chars[empty].flags = CF_PLAYER;
    world.chars[empty].luck = -4;
    int npc = first_npc();
    world.chars[npc].luck = -4;
    world.chars[npc].flags |= CF_SHUTUP;

    for (int day = 0; day < 4; day++) {
        world.globals->mdtime = 24 * 3600 - 1;
        world.globals->mdday = 297 + day;
        game().global_tick.tick();
        for (int cn : players) {
            d.add(world.chars[cn].luck);
            d.add((long long)world.chars[cn].flags);
        }
        d.add(world.chars[empty].luck);
        d.add(world.chars[npc].luck);
        d.add((long long)world.chars[npc].flags);
    }
    for (int cn : players) {
        fold_char(d, cn);
    }
    fold_records(d, world.globals);
    fold_log(d, file);
    CHECK(d.h == 9073209326307448110ULL);
}
