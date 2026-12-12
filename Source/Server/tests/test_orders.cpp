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
 * The orders (misc_action, DR_* codes): Character::follow_orders() follows
 * a character's order once no use, skill, goto or attack comes first.
 * Drop, pick up, give, use, bow and wave are their misc actions' follow();
 * turn faces the spot in misc_target1/2 (then the order ends); the three
 * build codes do nothing; an unknown code is logged and ends the order;
 * idle does nothing for a player.
 */
#include "testutil.h"

#include <string.h>

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "app/profiler.h"
#include "game/actions/action.h"
#include "game/npc/driver.h"
#include "characterize.h"

namespace {

const int litan = 1344; /* a player: no brain, nobody followed */
const int dorun = 1;

/* a free item record made into something to carry */
int new_item(Rng &r)
{
    for (int in = 1; in < MAXITEM; in++) {
        if (world.items[in].used == USE_EMPTY) {
            craft_item(in, r, 10, IF_TAKE | IF_USE);
            return in;
        }
    }
    FAIL("no free item");
    return 0;
}

/* Litan on the map facing right, light all around; the order's spot is
   the tile to the right; what each order needs is there */
struct Scene {
    OpenWorld w;
    int hand = 0, ground = 0;
    int m = 0;

    explicit Scene(int code)
    {
        srandom(1);
        game().item_pool.init();
        ensure_see_map();
        for (int y = 490; y <= 510; y++) {
            for (int x = 490; x <= 510; x++) {
                world.map[x + y * MAPX].light = 200;
            }
        }
        stand(litan, 500, 500);
        struct character &me = world.chars[litan];
        me.data[CHD_COMPANION] = 0;
        me.data[CHD_FOLLOWING] = 0;
        me.dir = DX_RIGHT;
        me.status = 1;
        me.citem = 0;
        me.attack_cn = me.goto_x = me.use_nr = me.skill_nr = 0;
        m = me.x + 1 + me.y * MAPX;
        REQUIRE(free_tile(m));
        Rng r(7);
        me.misc_action = code;
        me.misc_target1 = me.x + 1;
        me.misc_target2 = me.y;
        if (code == DR_DROP || code == DR_GIVE) {
            hand = new_item(r);
            world.items[hand].carried = litan;
            me.citem = hand;
        }
        if (code == DR_PICKUP || code == DR_USE) {
            ground = new_item(r);
            world.items[ground].x = me.x + 1;
            world.items[ground].y = me.y;
            world.items[ground].carried = 0;
            world.map[m].it = ground;
        }
        if (code == DR_GIVE) {
            int old = world.chars[dorun].x + world.chars[dorun].y * MAPX;
            if (world.map[old].ch == (unsigned)dorun) {
                world.map[old].ch = 0;
            }
            stand_on(dorun, m);
            REQUIRE(v(world.map[m].ch) == (unsigned)dorun);
            me.misc_target1 = dorun;
        }
    }

    unsigned long long digest() const
    {
        Digest d;
        fold_char(d, litan);
        fold_char(d, dorun);
        fold_bytes(d, &world.map[m], sizeof(world.map[m]));
        for (int in : {hand, ground}) {
            if (in) {
                fold_bytes(d, &world.items[in], sizeof(world.items[in]));
            }
        }
        return d.h;
    }
};

/* the order's code, the action it follows */
struct Pair {
    int order, act;
};
const Pair pairs[] = {{DR_DROP, ACT_DROP}, {DR_PICKUP, ACT_PICKUP}, {DR_GIVE, ACT_GIVE},
                      {DR_USE, ACT_USE},   {DR_BOW, ACT_BOW},       {DR_WAVE, ACT_WAVE}};

} // namespace

TEST_CASE("orders: drop, pick up, give, use, bow and wave follow their misc action")
{
    for (const Pair &p : pairs) {
        CAPTURE(p.order);
        unsigned long long by_order, by_action;
        int status2;
        {
            Scene s(p.order);
            Character(litan).follow_orders();
            by_order = s.digest();
            status2 = world.chars[litan].status2;
            CHECK(v(world.chars[litan].status) >= 160); /* the misc animation started */
        }
        {
            Scene s(p.order);
            action_by_code(p.act)->follow(Character(litan));
            by_action = s.digest();
        }
        CHECK(by_order == by_action);
        CHECK(status2 == p.act);
    }
}

TEST_CASE("orders: turn faces the spot, then ends; no direction fails")
{
    {
        Scene s(DR_TURN);
        world.chars[litan].misc_target1 = world.chars[litan].x;
        world.chars[litan].misc_target2 = world.chars[litan].y + 1; /* below: turn */
        Character(litan).follow_orders();
        CHECK(v(world.chars[litan].misc_action) == DR_TURN);
        CHECK(v(world.chars[litan].status) != 1); /* the turn started */
    }
    {
        Scene s(DR_TURN); /* to the right: already facing it */
        world.chars[litan].last_action = ERR_NONE;
        Character(litan).follow_orders();
        CHECK(v(world.chars[litan].misc_action) == DR_IDLE);
        CHECK(v(world.chars[litan].last_action) == ERR_SUCCESS);
    }
    {
        Scene s(DR_TURN);
        world.chars[litan].misc_target1 = world.chars[litan].x; /* its own tile */
        world.chars[litan].misc_target2 = world.chars[litan].y;
        world.chars[litan].last_action = ERR_NONE;
        Character(litan).follow_orders();
        CHECK(v(world.chars[litan].misc_action) == DR_TURN);
        CHECK(v(world.chars[litan].last_action) == ERR_FAILED);
    }
}

TEST_CASE("orders: idle and the build codes do nothing for a player")
{
    for (int code : {DR_IDLE, DR_SINGLEBUILD, DR_AREABUILD1, DR_AREABUILD2}) {
        CAPTURE(code);
        Scene s(code);
        unsigned long long before = s.digest();
        Character(litan).follow_orders();
        CHECK(s.digest() == before);
    }
}

TEST_CASE("orders: an unknown code is logged and ends the order")
{
    Scene s(DR_AREABUILD2 + 1);
    std::string log = logged([] { Character(litan).follow_orders(); });
    CHECK(log.find("unknown misc_action 11") != std::string::npos);
    CHECK(v(world.chars[litan].misc_action) == DR_IDLE);
}

TEST_CASE("orders: using a mine wall goes on, using anything else ends the order")
{
    for (int driver : {int(IDR_MINEWALL), 0}) {
        CAPTURE(driver);
        Scene s(DR_USE);
        world.items[s.ground].driver = driver;
        Character(litan).follow_orders();
        CHECK(v(world.chars[litan].status) >= 160); /* the use started */
        CHECK(v(world.chars[litan].last_action) == ERR_SUCCESS);
        CHECK(v(world.chars[litan].misc_action) == (driver == IDR_MINEWALL ? DR_USE : DR_IDLE));
    }
}

TEST_CASE("orders: each order is timed as its own profiler task")
{
    const struct {
        int order;
        const char *task;
    } timed[] = {{DR_DROP, "drv_dropto"}, {DR_PICKUP, "drv_pickup"}, {DR_GIVE, "drv_give"}, {DR_USE, "drv_use"},
                 {DR_BOW, "drv_bow"},     {DR_WAVE, "drv_wave"},     {DR_TURN, "drv_turn"}};

    for (const auto &t : timed) {
        CAPTURE(t.order);
        Scene s(t.order);
        Listener told(MAXPLAYER - 1);
        told.attach(litan);
        world.chars[litan].flags |= CF_PROF;
        game().profiler.clear();
        Character(litan).follow_orders();
        told.text(); /* what the order itself said */
        for (int n = 0; n < TICKS * Profiler::PROF_FREQ; n++) {
            game().profiler.tick();
        }
        std::string report = told.text();
        for (const auto &other : timed) {
            CAPTURE(other.task);
            CHECK((report.find(other.task) != std::string::npos) == (other.order == t.order));
        }
    }
}
