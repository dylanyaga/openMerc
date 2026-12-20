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
 * Characterisation test for using an item (item_use.cpp): the special use
 * through the item's kind, activating and deactivating with the light,
 * using up (hitpoints, endurance, mana, a spell, death by the item, the
 * rank needed), by a character or by the world, carried or on the ground
 * with the tile taken or free. Recorded on the code before it moved into
 * classes; see test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"

namespace {

void fold_light(Digest &d, int x, int y)
{
    for (int yy = y - 3; yy <= y + 3; yy++) {
        for (int xx = x - 3; xx <= x + 3; xx++) {
            if (xx >= 0 && yy >= 0 && xx < MAPX && yy < MAPY) {
                d.add(world.map[xx + yy * MAPX].light);
                d.add(world.map[xx + yy * MAPX].dlight);
            }
        }
    }
}

/* take cn off the map wherever it stands now */
void lift(int cn)
{
    for (int m : {world.chars[cn].x + world.chars[cn].y * MAPX, world.chars[cn].tox + world.chars[cn].toy * MAPX}) {
        if (m >= 0 && m < MAPX * MAPY) {
            if (world.map[m].ch == (unsigned)cn) {
                world.map[m].ch = 0;
            }
            if (world.map[m].to_ch == (unsigned)cn) {
                world.map[m].to_ch = 0;
            }
        }
    }
}

const int drivers[] = {IDR_NONE, IDR_LOCKPICK, IDR_BSCOIN, IDR_LEVER, IDR_HOLYWATER};

} // namespace

TEST_CASE("characterize: using an item")
{
    OpenWorld w;
    srandom(11);
    game().item_pool.init();
    ensure_see_map();

    int pl = 1352; /* Tomtane */
    REQUIRE(world.chars[pl].used != USE_EMPTY);
    int other = 0;
    for (int cn = 2; cn < MAXCHARS && !other; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && is_npc(cn)) {
            other = cn;
        }
    }
    REQUIRE(other);
    int m0 = tile_with(0);
    REQUIRE(m0);
    int x0 = m0 % MAPX, y0 = m0 / MAPX;
    stand(pl, x0, y0);
    struct character saved = world.chars[pl];

    Listener ear(MAXPLAYER - 1);
    ear.attach(pl);
    saved.connection = world.chars[pl].connection;

    Rng r(77);
    Digest d;
    const int in = STATS_ITEM1 + 10, target = STATS_ITEM1 + 11;

    for (int round = 0; round < 1500; round++) {
        lift(pl);
        world.chars[pl] = saved;
        stand(pl, x0, y0);
        int px = world.chars[pl].x, py = world.chars[pl].y;

        struct character &ch = world.chars[pl];
        ch.a_hp = r.range(0, 200) * 1000;
        ch.a_end = r.range(0, 200) * 1000;
        ch.a_mana = r.range(0, 200) * 1000;
        ch.points_tot = r.next(3) ? r.range(0, 3000000) : 0;
        ch.cerrno = r.range(0, 3);
        ch.flags &= ~(unsigned long long)(CF_UPDATE | CF_SAVEME);
        if (r.next(10) == 0) {
            ch.flags |= CF_BUILDMODE;
        }
        if (r.next(8) == 0) {
            ch.flags |= CF_NOMAGIC;
        }

        unsigned long long flags = 0;
        for (unsigned long long f : {IF_USE, IF_USESPECIAL, IF_USEACTIVATE, IF_USEDEACTIVATE, IF_USEDESTROY}) {
            if (r.next(2)) {
                flags |= f;
            }
        }
        craft_item(in, r, 1, flags);
        struct item &it = world.items[in];
        it.driver = drivers[r.next(5)];
        it.duration = r.next(2) ? r.range(1, 300) : 0;
        it.min_rank = r.next(2) ? r.range(0, 20) : 0;
        it.hp[0] = r.range(-250, 60);
        if (r.next(4) == 0) { /* lands just around the 500 that kills */
            ch.a_hp = r.range(1, 100) * 1000 + r.range(498, 501);
            it.hp[0] = -(ch.a_hp / 1000);
            it.flags |= IF_USE | IF_USEDESTROY;
            it.active = 0;
            it.min_rank = 0;
        }
        it.end[0] = r.range(-250, 60);
        it.mana[0] = r.range(-250, 60);
        if (r.next(3) == 0) {
            it.light[1] = it.light[0];
        }
        for (int k = 0; k < 10; k++) {
            it.data[k] = r.range(0, 5);
        }
        snprintf(it.reference, sizeof(it.reference), "a thing");
        snprintf(it.description, sizeof(it.description), "A thing.");

        /* a lever's target: an item on a tile near by */
        int tm = (px + 3) + (py + 2) * MAPX;
        craft_item(target, r, 1, IF_USE | (r.next(2) ? IF_USEACTIVATE : 0) | (r.next(2) ? IF_USEDEACTIVATE : 0));
        world.items[target].x = px + 3;
        world.items[target].y = py + 2;
        world.items[target].duration = r.range(0, 50);
        if (r.next(4)) {
            world.items[target].active = 0;
        }
        int old_target_tile = world.map[tm].it;
        world.map[tm].it = target;
        if (it.driver == IDR_LEVER) {
            it.data[IDD_LEVER_TARGET] = r.next(4) ? tm : tm + 1;
        }

        int carried = r.next(2);
        int m = (px + 1) + py * MAPX;
        int old_it = world.map[m].it;
        unsigned old_ch = world.map[m].ch, old_to = world.map[m].to_ch;
        if (carried) {
            it.carried = pl;
            int where = r.next(6);
            if (where < 4) {
                ch.citem = in;
            } else if (where == 4) {
                ch.item[r.next(40)] = in;
            } /* else said to be carried but not there (release fails) */
        } else {
            it.x = px + 1;
            it.y = py;
            world.map[m].it = in;
            int who = r.next(6);
            world.map[m].ch = who == 0 ? other : 0;
            world.map[m].to_ch = who == 1 ? other : 0;
        }

        int cn = r.next(5) == 0 ? 0 : pl;
        bool world_builds = cn == 0 && r.next(3) == 0; /* the world's use must not look at chars[0] */
        if (world_builds) {
            world.chars[0].flags |= CF_BUILDMODE;
        }
        Item(in).use(Character(cn), carried);
        world.chars[0].flags &= ~(unsigned long long)CF_BUILDMODE;

        d.add(round);
        d.add(world.chars[pl].cerrno);
        fold_char(d, pl);
        fold_bytes(d, &world.items[in], sizeof(world.items[in]));
        fold_bytes(d, &world.items[target], sizeof(world.items[target]));
        fold_light(d, px + 1, py);
        fold_light(d, px + 3, py + 2);
        ear.fold(d);

        lift(pl);
        world.map[m].it = old_it;
        world.map[m].ch = old_ch;
        world.map[m].to_ch = old_to;
        world.map[tm].it = old_target_tile;
        world.items[in].used = USE_EMPTY;
        world.items[target].used = USE_EMPTY;
    }

    /* out of range: nothing happens */
    lift(pl);
    world.chars[pl] = saved;
    stand(pl, x0, y0);
    world.chars[pl].cerrno = 7;
    craft_item(in, r, 1, IF_USE | IF_USEACTIVATE);
    struct item item0 = world.items[0];
    world.items[0].flags = IF_USE | IF_USEACTIVATE; /* item 0 is never used */
    world.items[0].duration = 33;
    Item(0).use(Character(pl), true);
    d.add(world.items[0].active);
    world.items[0] = item0;
    Item(MAXITEM).use(Character(pl), true);
    Item(in).use(Character(-1), true);
    Item(in).use(Character(MAXCHARS), true);
    d.add(world.chars[pl].cerrno);
    fold_bytes(d, &world.items[in], sizeof(world.items[in]));
    world.items[in].used = USE_EMPTY;

    MESSAGE("item use digest ", d.h);
    CHECK(d.h == 14408014456464556595ULL);
}
