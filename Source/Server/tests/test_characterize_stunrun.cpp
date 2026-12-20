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
 * Grolmy's high-level decision (StunrunBrain::high): fleeing in the best direction, stunning, helping a
 * friend, and walking between its home and the entry. Many scenes from fixed random numbers, each
 * digested whole (the Grolmy's record, the others' records, what high returned).
 */
#include "testutil.h"

#include <set>
#include <vector>

#include "core/server.h"
#include "app/game.h"
#include "game/npc/brain_data.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/brains/stunrun_brain.h"

#include "characterize.h"

namespace {

/* put cn on a free tile near (x, y), leaving the one it stood on */
void place(int cn, int x, int y)
{
    int old = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (world.map[old].ch == (unsigned)cn) {
        world.map[old].ch = 0;
    }
    stand(cn, x, y);
}

struct Counts {
    int fled = 0, stunned_at = 0, helped = 0, panicked = 0, key = 0, left_home = 0, reached_entry = 0, came_home = 0;
    int walked = 0;
};

} // namespace

TEST_CASE("characterize: Grolmy decides to flee, stun, help, or walk between home and the entry")
{
    OpenWorld w;
    srandom(23);
    game().item_pool.init();
    game().pathfinder.init();
    ensure_see_map();
    Digest d;
    Rng r(0x67011);
    Counts n;

    int grolm_t = 0;
    std::vector<int> other_t;
    for (int t = 1; t < MAXTCHARS; t++) {
        if (world.char_templates[t].used == USE_EMPTY) {
            continue;
        }
        if (world.char_templates[t].npc.special == NSP_STUNRUN && !grolm_t) {
            grolm_t = t;
        } else if (!world.char_templates[t].npc.special && other_t.size() < 4 &&
                   world.char_templates[t].hp[ST_BARE] >= 20) {
            other_t.push_back(t);
        }
    }
    REQUIRE(grolm_t);
    REQUIRE(other_t.size() == 4);

    capture_stderr([&] {
        Npc g = Npc::spawn(grolm_t, 0);
        REQUIRE(g);
        std::vector<int> friends, foes;
        for (int k = 0; k < 3; k++) {
            Npc f = Npc::spawn(grolm_t, 0);
            REQUIRE(f);
            friends.push_back(f.nr());
        }
        for (int t : other_t) {
            Npc f = Npc::spawn(t, 0);
            REQUIRE(f);
            world.chars[f.nr()].any.group = world.chars[g.nr()].any.group + 5;
            foes.push_back(f.nr());
        }
        const int cn = g.nr();
        const int home = world.chars[cn].any.group;
        for (int f : friends) {
            world.chars[f].any.group = home;
        }
        std::vector<int> all = friends;
        all.insert(all.end(), foes.begin(), foes.end());

        for (int scene = 0; scene < 4000; scene++) {
            globals()->ticker = 100000 + scene * 600;
            const int ticker = globals()->ticker;
            struct character &c = world.chars[cn];
            const int kind = scene % 7;

            /* where Grolmy stands: anywhere, or near its home or the entry */
            int x = r.range(30, MAPX - 30), y = r.range(30, MAPY - 30);
            if (kind == 4) {
                x = 217 + r.range(-2, 2), y = 349 + r.range(-2, 2);
            } else if (kind == 5) {
                x = 264 + r.range(-12, 12), y = 317 + r.range(-12, 12);
            } else if (kind == 6) {
                x = 222 + r.range(-8, 8), y = 335 + r.range(-6, 6);
            }
            place(cn, x, y);
            for (int o : all) {
                place(o, c.x + r.range(-7, 7), c.y + r.range(-7, 7));
                world.chars[o].a_hp = world.chars[o].hp[ST_TOTAL] * r.range(100, 1000);
                world.chars[o].skill[SK_RESIST][ST_TOTAL] = r.range(1, 120);
            }

            if (kind == 3) { /* hemmed in: seven of the eight tiles around it are taken */
                std::vector<int> around;
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        if (dx || dy) {
                            around.push_back((c.x + dx) + (c.y + dy) * MAPX);
                        }
                    }
                }
                int free_one = r.next(8);
                for (int i = 0, k = 0; i < 8; i++) {
                    if (i != free_one) {
                        stand_on(all[k++], around[i]);
                    }
                }
            }

            c.a_hp = c.hp[ST_TOTAL] * r.range(300, 1000);
            c.a_end = r.range(0, 30000);
            c.a_mana = c.mana[ST_TOTAL] * r.range(50, 1000);
            c.skill[SK_STUN][ST_TOTAL] = r.range(1, 150);
            c.dir = r.range(1, 8);
            StunrunData s{Character(cn)};
            for (int i = 0; i < 20; i++) {
                int who = r.next(3) ? all[r.next((int)all.size())] : 0;
                s.set_seen(i, who);
                world.chars[cn].npc_state.stunrun.seen_time[i] = ticker - r.range(0, 150);
            }
            for (int i = 0; i < 5; i++) {
                world.chars[cn].npc_state.stunrun.hurt[i] = r.next(2) ? all[r.next((int)all.size())] : 0;
                world.chars[cn].npc_state.stunrun.hurt_time[i] = ticker - r.range(0, 150);
            }
            s.set_attacker(r.next(3) ? 0 : all[r.next((int)all.size())]);
            s.set_attacktime(ticker - r.range(0, 150));
            s.set_state(kind == 4 ? 2 : kind == 5 ? 1 : (kind == 6 ? 0 : r.range(0, 2)));
            s.set_hometime(kind == 6 ? ticker - hours(1) - r.range(0, 500)
                                     : (r.next(2) ? 0 : ticker - r.range(0, 5000)));
            s.set_slowtime(r.next(2) ? 0 : ticker - r.range(0, 1000));
            s.set_runs(r.range(0, 3));
            if (r.next(3) == 0) {
                c.mode = r.range(0, 2);
            }
            if (kind >= 4) { /* at peace: nobody near, nothing remembered, healthy */
                for (int o : all) {
                    place(o, r.range(30, 60), r.range(30, 60));
                }
                for (int i = 0; i < 20; i++) {
                    s.set_seen(i, 0);
                }
                for (int i = 0; i < 5; i++) {
                    world.chars[cn].npc_state.stunrun.hurt[i] = 0;
                }
                s.set_attacker(0);
                c.a_hp = c.hp[ST_TOTAL] * 1000;
                c.a_mana = c.mana[ST_TOTAL] * 1000;
                s.set_slowtime(r.next(4) ? 0 : ticker - r.range(0, 1000));
                if (kind == 6 && r.next(2)) { /* somebody else in the home area */
                    place(foes[0], r.range(212, 232), r.range(322, 332));
                }
            }

            const int state0 = s.state(), runs0 = s.runs();
            const bool key0 = !Character(cn).hand().empty();
            const int ret = npc_brain(NSP_STUNRUN).high(g);

            d.add(ret);
            fold_char(d, cn);
            for (int o : all) {
                fold_char(d, o);
            }
            if (c.goto_x) {
                n.walked++;
            }
            if (c.mode == 2) {
                n.fled++;
            }
            if (c.attack_cn) {
                n.panicked++;
            }
            if (!key0 && !Character(cn).hand().empty()) {
                n.key++;
            }
            if (state0 == 0 && s.state() == 1) {
                n.left_home++;
            }
            if (state0 == 1 && s.state() == 2) {
                n.reached_entry++;
            }
            if (state0 == 2 && s.state() == 0 && s.runs() == runs0 + 1) {
                n.came_home++;
            }
        }
    });
    INFO("fled ", n.fled, " walked ", n.walked, " panicked ", n.panicked, " key ", n.key, " left home ", n.left_home,
         " entry ", n.reached_entry, " home ", n.came_home);
    CHECK(n.fled > 20);
    CHECK(n.walked > 100);
    CHECK(n.panicked > 0);
    CHECK(n.key > 5);
    CHECK(n.left_home > 5);
    CHECK(n.reached_entry > 5);
    CHECK(n.came_home > 5);
    CHECK(d.h == 17776088832479122839ULL);
}
