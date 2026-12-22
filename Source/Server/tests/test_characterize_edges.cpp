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
 * Edges the broad tests reach too rarely, found by mutation checks before
 * merging near-identical functions: an NPC fetching or using at a spot from
 * each side (a digest, recorded on the code before the merge), worn and held
 * items that step down, the templates and settings of spawners and nests.
 */
#include "testutil.h"

#include <vector>

#include "core/server.h"
#include "game/items/item_ticker.h"
#include "game/npc/driver.h"
#include "app/game.h"

#include "characterize.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"

namespace {

/* cn off the map (its tile no longer holds it) */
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

} // namespace

TEST_CASE("characterize: an NPC fetching and using at a spot, from each side")
{
    OpenWorld w;
    srandom(9);
    game().item_pool.init();
    ensure_see_map();
    game().pathfinder.init();

    std::vector<int> npcs = chars_where(is_npc, 50);
    REQUIRE(npcs.size() > 5);
    const int cn = npcs[3];
    struct character &c = world.chars[cn];
    int m0 = 0; /* a free 5x5 spot well inside the map */
    for (int m = 200 * MAPX + 200; m < (MAPY - 200) * MAPX && !m0; m++) {
        bool ok = m % MAPX > 200 && m % MAPX < MAPX - 200;
        for (int dy = -2; dy <= 2 && ok; dy++) {
            for (int dx = -2; dx <= 2 && ok; dx++) {
                ok = free_tile(m + dx + dy * MAPX);
            }
        }
        if (ok) {
            m0 = m;
        }
    }
    REQUIRE(m0);
    int x0 = m0 % MAPX, y0 = m0 / MAPX;
    Digest d;
    static const int sides[][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {2, 0}, {0, 2}, {1, 1}};
    static const int dirs[] = {DX_RIGHT, DX_LEFT, DX_UP, DX_DOWN, DX_LEFTUP, DX_RIGHTDOWN};

    for (const auto &s : sides) {
        for (int dir : dirs) {
            for (int failed = 0; failed < 2; failed++) {
                for (int hand = 0; hand < 2; hand++) {
                    for (int what = 0; what < 4; what++) { /* pick_up_from, use_at, go_pick_up, go_use */
                        lift(cn);
                        stand_on(cn, (x0 + s[0]) + (y0 + s[1]) * MAPX);
                        c.dir = (unsigned char)dir;
                        c.cerrno = failed ? ERR_FAILED : ERR_NONE;
                        c.citem = hand ? 1 : 0;
                        c.status = 0;
                        c.goto_x = c.goto_y = 0;
                        int ret = what == 0   ? Character(cn).pick_up_from(x0, y0)
                                  : what == 1 ? Character(cn).use_at(x0, y0)
                                  : what == 2 ? Character(cn).go_pick_up(x0, y0)
                                              : Character(cn).go_use(x0, y0);
                        d.add(ret);
                        d.add(c.dir);
                        d.add(c.status);
                        d.add(c.status2);
                        d.add(c.cerrno);
                        d.add(c.goto_x);
                        d.add(c.goto_y);
                        d.add(c.misc_action);
                    }
                }
            }
        }
    }
    c.citem = 0;

    MESSAGE("spot digest ", d.h);
    CHECK(d.h == 6202680506804387317ULL);
}

TEST_CASE("wear: a worn item that steps down updates the character, a held one does not")
{
    OpenWorld w;
    game().item_pool.init();
    const int dorun = 1;
    struct character &ch = world.chars[dorun];

    for (bool held : {false, true}) {
        for (int dam : {10, 60}) { /* 50 + 10 stays under 100, 50 + 60 steps down */
            CAPTURE(held);
            CAPTURE(dam);
            Item it = Item::create(IT_BLANK);
            REQUIRE(it);
            it->carried = dorun;
            it->max_damage = 100;
            it->current_damage = 50;
            it->damage_state = 0;
            it->max_age[0] = it->max_age[1] = 0;
            ch.worn[WN_BODY] = 0;
            ch.citem = 0;
            ch.flags &= ~(unsigned long long)CF_UPDATE;
            if (held) {
                ch.citem = it.nr();
                Character(dorun).damage_held(dam);
            } else {
                ch.worn[WN_BODY] = it.nr();
                Character(dorun).damage_worn(WN_BODY, dam);
            }
            CHECK(v(it->damage_state) == (dam == 60 ? 1 : 0));
            bool updated = (ch.flags & CF_UPDATE) != 0;
            CHECK(updated == (!held && dam == 60));
            it->used = USE_EMPTY;
        }
    }
}

TEST_CASE("spawners: the templates named in the choice slots replace the built-in ones")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    Item grave = Item::create(IT_BLANK);
    REQUIRE(grave);
    grave->driver = IDR_GRAVE;
    CHECK(chosen_spawn_template(grave) == 0);
    grave->data[IDD_CHOICE1ST] = MAXTCHARS; /* no such template: left out */
    CHECK(chosen_spawn_template(grave) == 0);
    grave->data[IDD_CHOICE_LAST] = CT_SPIDER1ST;
    CHECK(chosen_spawn_template(grave) == CT_SPIDER1ST);
    grave->driver = IDR_SPIDERWEB; /* a nest keeps its settings in slots 7 and 8: no choices there */
    CHECK(chosen_spawn_template(grave) == 0);
    grave->driver = IDR_GRAVE;

    int m = 0;
    for (int x = 100; x < MAPX - 100 && !m; x++) {
        if (free_tile(x + 300 * MAPX)) {
            m = x + 300 * MAPX;
        }
    }
    REQUIRE(m);
    grave->x = (short)(m % MAPX);
    grave->y = (short)(m / MAPX);
    world.map[m].it = grave.nr();
    item_kind(IDR_GRAVE).use(Character(0), grave);
    const int made = (int)GraveData(grave).spawned();
    REQUIRE(made);
    CHECK(world.chars[made].temp == CT_SPIDER1ST);
}

TEST_CASE("nests: the guard count and pace set on the item are kept to")
{
    OpenWorld w;
    srandom(7);
    game().item_pool.init();
    ensure_see_map();
    int m = 0;
    for (int x = 100; x < MAPX - 100 && !m; x++) {
        if (free_tile(x + 300 * MAPX)) {
            m = x + 300 * MAPX;
        }
    }
    REQUIRE(m);
    Item web = Item::create(IT_BLANK);
    REQUIRE(web);
    web->driver = IDR_SPIDERWEB;
    web->flags |= IF_TAKE;
    web->carried = 0;
    web->x = (short)(m % MAPX);
    web->y = (short)(m / MAPX);
    web->active = 0;
    web->duration = 0;
    web->data[IDD_NEST_GUARDS] = 2;
    web->data[IDD_NEST_SECONDS] = 1; /* every visit */
    world.map[m].it = web.nr();
    for (int sweep = 0; sweep < 6; sweep++) {
        for (int t = 0; t < MAPY / 4; t++) {
            game().item_ticker.tick();
        }
    }
    CHECK(web->data[1] != 0);
    CHECK(web->data[2] != 0);
    CHECK(web->data[3] == 0);
}
