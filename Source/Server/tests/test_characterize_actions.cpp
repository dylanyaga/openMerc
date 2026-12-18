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
 * Characterisation tests for actions (act.cpp): starting them (moving,
 * turning, attacking, giving, bowing, waving, skills, picking up, using,
 * dropping) at every facing and at the map's edges, with the tiles around
 * blocked or free; and carrying them out tick by tick (the status
 * counter, speed, the moves and turns, the misc actions with items on the
 * tile in front). Recorded on the code before it moved into classes; see
 * test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"

namespace {

/* the tick cycle at 0, and the measured load fixed, for a test that runs the tick's executors */
void cycle_to_zero(void)
{
    while (game().tick_counters.cycle() != 0) {
        game().tick_counters.advance();
    }
    world.globals->load = 0;
    world.globals->load_avg = 0;
}

void next_cycle(void)
{
    game().tick_counters.advance();
    world.globals->load = 0;
    world.globals->load_avg = 0;
}

int edge(Rng &r, int size)
{
    static const int offs[] = {0, 1, 2, 3};
    switch (r.next(4)) {
    case 0:
        return offs[r.next(4)];
    case 1:
        return size - 1 - offs[r.next(4)];
    default:
        return r.range(4, size - 5);
    }
}

/* the tiles around m made up: someone there or arriving, a wall, a blocking item */
void scatter_around(Rng &r, int m, int self, const std::vector<int> &others, int item_base)
{
    int k = 0;
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            int t = m + dx + dy * MAPX;
            if (t < 0 || t >= MAPX * MAPY || t == m) {
                continue;
            }
            struct map &tile = world.map[t];
            tile.ch = r.next(6) == 0 ? others[r.next((int)others.size())] : 0;
            tile.to_ch = r.next(8) == 0 ? others[r.next((int)others.size())] : 0;
            tile.flags = (tile.flags & ~(unsigned long long)MF_MOVEBLOCK) | (r.next(7) == 0 ? MF_MOVEBLOCK : 0);
            if (r.next(5) == 0) {
                int in = item_base + k;
                craft_item(in, r, 1, r.next(2) ? IF_MOVEBLOCK : 0);
                tile.it = in;
            } else {
                tile.it = 0;
            }
            if (tile.ch == (unsigned)self) {
                tile.ch = 0;
            }
            k++;
        }
    }
}

void fold_around(Digest &d, int m)
{
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            int t = m + dx + dy * MAPX;
            if (t >= 0 && t < MAPX * MAPY) {
                d.add(world.map[t].to_ch);
            }
        }
    }
}

} // namespace

TEST_CASE("rules: starting actions: moving, turning, attacking, giving, using, at every facing and every edge")
{
    OpenWorld w;
    Digest d;
    Rng r(0xac75);

    ensure_see_map();
    game().item_pool.init();
    srandom(83);
    std::vector<int> npcs = chars_where(is_npc, 300);
    REQUIRE(npcs.size() == 300);
    void (*starters[])(int) = {[](int cn) { Character(cn).act_move(DX_UP); },
                               [](int cn) { Character(cn).act_move(DX_DOWN); },
                               [](int cn) { Character(cn).act_move(DX_LEFT); },
                               [](int cn) { Character(cn).act_move(DX_RIGHT); },
                               [](int cn) { Character(cn).act_move(DX_LEFTUP); },
                               [](int cn) { Character(cn).act_move(DX_LEFTDOWN); },
                               [](int cn) { Character(cn).act_move(DX_RIGHTUP); },
                               [](int cn) { Character(cn).act_move(DX_RIGHTDOWN); },
                               [](int cn) { Character(cn).act_turn_step(DX_UP); },
                               [](int cn) { Character(cn).act_turn_step(DX_DOWN); },
                               [](int cn) { Character(cn).act_turn_step(DX_LEFT); },
                               [](int cn) { Character(cn).act_turn_step(DX_RIGHT); },
                               [](int cn) { Character(cn).act_turn_step(DX_LEFTUP); },
                               [](int cn) { Character(cn).act_turn_step(DX_LEFTDOWN); },
                               [](int cn) { Character(cn).act_turn_step(DX_RIGHTUP); },
                               [](int cn) { Character(cn).act_turn_step(DX_RIGHTDOWN); },
                               [](int cn) { Character(cn).act_attack(); },
                               [](int cn) { Character(cn).act_give(); },
                               [](int cn) { Character(cn).act_bow(); },
                               [](int cn) { Character(cn).act_wave(); },
                               [](int cn) { Character(cn).act_skill(); },
                               [](int cn) { Character(cn).act_pickup(); },
                               [](int cn) { Character(cn).act_use(); },
                               [](int cn) { Character(cn).act_drop(); }};
    const int nstart = (int)(sizeof(starters) / sizeof(starters[0]));

    capture_stderr([&] {
        for (int round = 0; round < 30000; round++) {
            int cn = npcs[r.next(300)];
            struct character &c = world.chars[cn];
            int ox = c.x, oy = c.y;
            int m0 = ox + oy * MAPX;
            c.x = (unsigned short)edge(r, MAPX);
            c.y = (unsigned short)edge(r, MAPY);
            int m = c.x + c.y * MAPX;
            c.dir = r.next(12) == 0 ? r.range(0, 11) : r.range(1, 8);
            c.flags = (c.flags & ~CF_SIMPLE) | (r.next(5) == 0 ? CF_SIMPLE : 0);
            c.status = 0;
            c.status2 = 0;
            c.cerrno = 77;
            c.tox = c.toy = 0;
            c.escape_timer = r.next(2) ? 0 : 10;
            for (int e = 0; e < 4; e++) { /* enemies who may hold it (can_flee) */
                int co = r.next(6) == 0 ? npcs[r.next(300)] : 0;
                c.enemy[e] = co;
                if (co) {
                    world.chars[co].current_enemy = r.next(2) ? cn : 0;
                    world.chars[co].attack_cn = r.next(2) ? cn : 0;
                }
            }
            c.lastattack = r.next(3);
            scatter_around(r, m, cn, npcs, STATS_ITEM1 + (round % 100) * 8);
            int k = r.next(nstart + 3);
            if (k < nstart) {
                starters[k](cn);
            } else if (k == nstart) {
                Character(cn).act_turn(r.next(10) == 0 ? r.range(-1, 11) : r.range(1, 8));
            } else if (k == nstart + 1) {
                world.globals->ticker = r.range(0, 100000);
                Character(cn).act_idle();
            } else {
                int worn = STATS_ITEM1 + 1900 + r.next(20);
                craft_item(worn, r, r.range(1, 30), 0);
                int slot = r.next(20);
                int keep = c.worn[slot];
                c.worn[slot] = worn;
                d.add(Character(cn).wears(world.items[worn].temp));
                d.add(Character(cn).wears(r.range(1, 30)));
                c.worn[slot] = keep;
                d.add(Tile(m).can_enter());
                d.add(Character(cn).wears(r.range(1, 500)));
                Character(cn).reset_status();
            }
            d.add(k);
            d.add(c.cerrno);
            d.add(c.status);
            d.add(c.status2);
            d.add(c.tox);
            d.add(c.toy);
            d.add(c.dir);
            d.add(c.lastattack);
            d.add(c.enemy[0] | c.enemy[1] << 16);
            fold_around(d, m);
            /* back where it was */
            c.x = c.tox = (unsigned short)ox;
            c.y = c.toy = (unsigned short)oy;
            if (world.map[m0].ch == 0) {
                world.map[m0].ch = cn;
            }
            c.status = 0;
            for (int e = 0; e < 4; e++) {
                c.enemy[e] = 0;
            }
        }
    });
    CHECK(d.h == 2870971423950999485ULL);
}

TEST_CASE("rules: carrying out actions tick by tick: walking, turning, attacking, picking up, dropping, using, giving")
{
    OpenWorld w;
    Digest d;
    Rng r(0x7106);

    ensure_see_map();
    game().item_pool.init();
    srandom(89);
    game().pathfinder.init(); /* the player's own plans after an action may walk (serve sets it up) */
    cycle_to_zero();
    std::vector<int> npcs = chars_where(is_npc, 300);
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 2);
    int pa = pl[0], pb = pl[1];

    capture_stderr([&] {
        Listener la(MAXPLAYER - 1), lb(MAXPLAYER - 2);
        stand(pa, world.chars[npcs[20]].x, world.chars[npcs[20]].y);
        stand(pb, world.chars[npcs[20]].x, world.chars[npcs[20]].y);
        la.attach(pa);
        lb.attach(pb);
        for (int round = 0; round < 30000; round++) {
            int cn = r.next(3) == 0 ? pa : npcs[r.next(300)];
            struct character &c = world.chars[cn];
            if (c.used != USE_ACTIVE || (c.flags & CF_BODY)) {
                continue;
            }
            int kind = r.next(10);
            int st;
            if (kind < 3) { /* the last tick of a walk: the move happens */
                static const int walk_end[] = {23, 31, 39, 47, 59, 71, 83, 95};
                st = walk_end[r.next(8)];
            } else if (kind < 5) { /* the last tick of a turn */
                st = 99 + 4 * r.next(16);
            } else if (kind < 8) { /* the last tick of a misc action */
                static const int misc_end[] = {167, 175, 183, 191};
                st = misc_end[r.next(4)];
            } else { /* anywhere, and a few that don't exist */
                st = r.next(20) == 0 ? r.range(192, 260) : r.range(0, 191);
            }
            c.status = st;
            c.status2 = r.next(15) == 0 ? r.range(-1, 12) : r.range(0, 9);
            if (kind >= 5 && kind < 8 && r.next(3) == 0) {
                c.status2 = 2; /* drops: more of them */
            }
            /* where a character can stand (place_at: 1 .. MAPX - 2): the random
               states set below include half-done walks, which the tick then
               finishes; from the edge they carried a character off the map, a
               little further each round (no real walk starts there: act_move
               refuses it) */
            c.x = c.tox = min(max((int)c.x, 1), MAPX - 2);
            c.y = c.toy = min(max((int)c.y, 1), MAPY - 2);
            /* a misc action at the map's edge: there for this tick only (not on the map) */
            int ex = c.x, ey = c.y;
            bool at_edge = kind >= 5 && kind < 8 && r.next(5) == 0;
            if (at_edge) {
                c.status2 = r.next(2) ? 1 : 4; /* picking up or using what lies beyond */
                /* the outermost tiles a character can stand on (place_at: 1 .. MAPX - 2) */
                c.x = r.next(2) ? 1 + r.next(2) : MAPX - 2 - r.next(2);
                c.y = r.next(2) ? 1 + r.next(2) : MAPY - 2 - r.next(2);
                if (r.next(2)) {
                    c.x = ex;
                } else if (r.next(2)) {
                    c.y = ey;
                }
            }
            if (cn == pa && r.next(4) == 0) { /* a full inventory, or only the last slot free */
                for (int n = 0; n < 40; n++) {
                    if (!c.item[n]) {
                        c.item[n] = STATS_ITEM1 + 1400 + n;
                    }
                }
                if (r.next(2)) {
                    c.item[39] = 0;
                }
            }
            if (cn == pa && !at_edge) { /* pb hears what pa does */
                move_next_to(pb, pa);
            }
            c.speed = r.next(3) ? 0 : r.range(0, 19);
            c.stunned = r.next(15) == 0;
            c.flags = (c.flags & ~CF_STONED) | (r.next(20) == 0 ? CF_STONED : 0);
            c.dir = r.next(15) == 0 ? r.range(0, 10) : r.range(1, 8);
            int fx = c.x, fy = c.y;
            switch (c.dir) {
            case DX_UP:
                fy--;
                break;
            case DX_DOWN:
                fy++;
                break;
            case DX_LEFT:
                fx--;
                break;
            case DX_RIGHT:
                fx++;
                break;
            }
            int fm = fx + fy * MAPX;
            if (fx < 0 || fx >= MAPX || fy < 0 || fy >= MAPY) { /* off the map (x 1024 wrapped into the next row) */
                fx = c.x, fy = c.y;
                fm = c.x + c.y * MAPX;
            }
            if (c.status2 == 2 && r.next(2) && !world.map[fm].ch) { /* room to drop */
                world.map[fm].it = 0;
                world.map[fm].flags &= ~(unsigned long long)MF_MOVEBLOCK;
            }
            if (!world.map[fm].ch && r.next(8) == 0) {
                world.map[fm].to_ch = npcs[r.next(300)];
            } else if (r.next(3) == 0) {
                world.map[fm].to_ch = 0;
            }
            /* the tile in front: an item to take, use or step on, money, or nothing */
            if (r.next(2) && !world.map[fm].it) {
                int in = STATS_ITEM1 + round % 600;
                unsigned long long f = 0;
                int what = r.next(5);
                f |= what == 0   ? IF_TAKE
                     : what == 1 ? (IF_TAKE | IF_MONEY)
                     : what == 2 ? (r.next(2) ? IF_USE : IF_USESPECIAL)
                     : what == 3 ? IF_STEPACTION
                                 : 0;
                craft_item(in, r, 1, f);
                world.items[in].value = r.range(1, 5000);
                world.items[in].x = fx;
                world.items[in].y = fy;
                world.map[fm].it = in;
                if (world.items[in].active ? world.items[in].light[1] : world.items[in].light[0]) {
                    game().map.add_light(fx, fy,
                                         world.items[in].active ? world.items[in].light[1] : world.items[in].light[0]);
                }
            }
            /* what it holds */
            int h = r.next(5);
            if (h == 0) {
                int in = STATS_ITEM1 + 700 + round % 600;
                craft_item(in, r, r.next(4) == 0 ? IT_LAGSCROLL : 1, IF_TAKE);
                world.items[in].carried = cn;
                c.citem = in;
            } else if (h == 1) {
                static const int golds[] = {1,    2,    3,     9,     10,     99,     100,    999,
                                            1000, 9999, 10000, 99999, 100000, 999999, 1000000};
                c.citem = 0x80000000u | golds[r.next(15)];
            } else if (h == 2) {
                c.citem = 0;
            }
            /* whom it attacks */
            c.attack_cn = 0;
            if (int co = world.map[fm].ch; co && r.next(3) && world.chars[co].used == USE_ACTIVE) {
                c.attack_cn = co; /* the one in front, maybe just stepping away */
                if (r.next(4) == 0) {
                    world.chars[co].frx = fx;
                    world.chars[co].fry = fy;
                }
            }
            c.skill_target2 = r.range(0, 50); /* the skill a misc skill action uses */
            c.skill_target1 = r.next(2) ? npcs[r.next(300)] : 0;
            /* the AI that runs after an action is not pinned here: NPCs sleep, the player has no plans */
            c.skill_nr = 0;
            c.use_nr = 0;
            c.goto_x = c.goto_y = 0;
            if (cn != pa) {
                c.data[CHD_AWAKE] = 0;
                c.flags &= ~CF_NOSLEEP;
            }
            if (r.next(3) == 0) {
                next_cycle();
            }
            int oldm = c.x + c.y * MAPX;

            Character(cn).act();

            fold_char(d, cn);
            if (int front = world.map[fm].ch; front && front != cn) {
                fold_char(d, front);
            }
            d.add(world.map[fm].it);
            d.add(world.map[fm].ch);
            d.add(world.map[oldm].ch);
            d.add(world.map[fm].light);
            if (world.map[fm].it) {
                fold_bytes(d, &world.items[world.map[fm].it], sizeof(struct item));
            }
            fold_bytes(d, &world.items[STATS_ITEM1 + round % 600], sizeof(struct item)); /* also when taken */
            la.fold(d);
            lb.fold(d);
            if (at_edge) {
                c.x = ex;
                c.y = ey;
            }
            if (c.citem && !(c.citem & 0x80000000) && c.citem >= (unsigned)STATS_ITEM1) {
                c.citem = 0;
            }
            for (int n = 0; n < 40; n++) {
                if (c.item[n] >= (unsigned)STATS_ITEM1) {
                    c.item[n] = 0;
                }
            }
        }
    });
    CHECK(d.h == 11049059572227434195ULL);
}
