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
 * Characterisation test for the effects' tick (effect_behaviour.cpp):
 * every effect type with made-up but plausible data (tiles free or taken,
 * NPCs that die with and without belongings, tombs, respawn timers that
 * turn into mists in the same tick, item animations with and without a
 * monster, items that respawn with a mine's support beam near or an item
 * in the way, queued spells), run tick by tick. Recorded on the code
 * before it moved into classes; see test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <vector>

#include "core/server.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"
#include "game/effects/effect_kind.h"

namespace {

int random_free_tile(Rng &r)
{
    for (int tries = 0; tries < 100000; tries++) {
        int x = r.range(20, MAPX - 21), y = r.range(20, MAPY - 21);
        int m = x + y * MAPX;
        if (free_tile(m)) {
            return m;
        }
    }
    FAIL("no free tile");
    return 0;
}

void fold_tiles(Digest &d, const std::vector<int> &tiles)
{
    for (int m : tiles) {
        for (int dy = -2; dy <= 2; dy++) {
            for (int dx = -2; dx <= 2; dx++) {
                const struct map &t = world.map[m + dx + dy * MAPX];
                d.add((long long)t.flags);
                d.add(t.it);
                d.add(t.ch);
            }
        }
    }
}

} // namespace

TEST_CASE("characterize: the effects' tick")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    ensure_see_map();

    std::vector<int> npc_temps, item_temps, npcs, players;
    for (int t = 1; t < MAXTCHARS; t++) {
        if (world.char_templates[t].used != USE_EMPTY && (world.char_templates[t].flags & CF_RESPAWN) &&
            !(world.char_templates[t].flags & CF_PLAYER) && npc_temps.size() < 40) {
            npc_temps.push_back(t);
        }
    }
    for (int t = 1; t < MAXTITEM; t++) {
        if (world.item_templates[t].used != USE_EMPTY && (world.item_templates[t].flags & IF_TAKE) &&
            item_temps.size() < 40) {
            item_temps.push_back(t);
        }
    }
    npcs = chars_where(is_npc, 400);
    players = the_players();
    REQUIRE(npc_temps.size() >= 10);
    REQUIRE(item_temps.size() >= 10);
    REQUIRE(npcs.size() >= 100);
    REQUIRE(!players.empty());

    Rng r(1234);
    Digest d;
    std::vector<int> tiles;
    int item_slot = STATS_ITEM1 + 100, next_npc = 0, beam_at = 0;

    for (int batch = 0; batch < 6; batch++) {
        for (int k = 0; k < 60; k++) {
            int type = r.range(FX_INJURED, FX_TELEPORTMIST);
            int m = random_free_tile(r), x = m % MAPX, y = m / MAPX;
            int dur = r.range(0, 12);
            int fn = 0;

            switch (type) {
            case FX_RESPAWNTIMER:
            case FX_RESPAWNMIST: {
                int temp = npc_temps[r.next((int)npc_temps.size())];
                if (r.next(3) == 0) {
                    world.map[m].flags |= MF_MOVEBLOCK; /* can't enter: waits */
                }
                fn = fx_add_effect(type, type == FX_RESPAWNTIMER ? r.range(0, 3) : r.range(0, 10), x, y, temp);
                break;
            }
            case FX_DEATHMIST: {
                int co = npcs[next_npc++ % npcs.size()];
                if (r.next(2)) { /* nothing left on it: no tomb */
                    memset(world.chars[co].item, 0, sizeof(world.chars[co].item));
                    memset(world.chars[co].worn, 0, sizeof(world.chars[co].worn));
                    world.chars[co].citem = 0;
                    world.chars[co].gold = 0;
                }
                if (r.next(4) == 0) {
                    world.chars[co].flags &= ~(unsigned long long)CF_RESPAWN;
                } else {
                    world.chars[co].flags |= CF_RESPAWN;
                }
                if (r.next(2) == 0) {
                    world.chars[co].temp = r.next(2) ? CT_RATLINGKING : CT_GREENLINGKING;
                }
                int cm = world.chars[co].x + world.chars[co].y * MAPX;
                fn = fx_add_effect(type, r.range(0, 10), world.chars[co].x, world.chars[co].y, co);
                world.effects[fn].data[FXD_KILLER] = r.next(2) ? players[r.next((int)players.size())] : 0;
                if (r.next(4) == 0) { /* nowhere to put the grave */
                    for (int dy = -2; dy <= 2; dy++) {
                        for (int dx = -2; dx <= 2; dx++) {
                            world.map[cm + dx + dy * MAPX].flags |= MF_MOVEBLOCK;
                        }
                    }
                }
                tiles.push_back(cm);
                break;
            }
            case FX_TOMB: {
                int co = npcs[next_npc++ % npcs.size()];
                world.chars[co].data[CHD_BODY_PLAYER] = r.next(2);
                fn = fx_add_effect(type, r.range(20, 28), x, y, co);
                world.effects[fn].data[FXD_KILLER] = r.next(2) ? players[r.next((int)players.size())] : 0;
                world.globals->mdday = r.range(1, 6);
                break;
            }
            case FX_ITEMANIM: {
                int in = item_slot++;
                craft_item(in, r, 1, 0);
                world.items[in].x = x;
                world.items[in].y = y;
                world.map[m].it = in;
                int monster = r.next(2) ? npc_temps[r.next((int)npc_temps.size())] : 0;
                fn = fx_add_effect(type, r.range(1, 12), in, monster, 0);
                break;
            }
            case FX_RESPAWNITEM: {
                int temp = item_temps[r.next((int)item_temps.size())];
                int what = r.next(3) ? 0 : r.next(4);
                if (what == 0) { /* a support beam near: wait */
                    int in = item_slot++;
                    craft_item(in, r, IT_SUPPORTBEAM, 0);
                    world.items[in].active = r.next(3) ? 1 : 0;
                    int bm = m + beam_at % 5 - 2 + (beam_at / 5 % 5 - 2) * MAPX;
                    beam_at++;
                    world.items[in].x = bm % MAPX;
                    world.items[in].y = bm / MAPX;
                    world.map[bm].it = in;
                } else if (what == 1) { /* an item in the way */
                    int in = item_slot++;
                    craft_item(in, r, 1, 0);
                    world.items[in].x = x;
                    world.items[in].y = y;
                    world.map[m].it = in;
                } else if (what == 2) { /* someone there */
                    world.map[m].ch = players[0];
                }
                fn = fx_add_effect(type, r.range(0, 3), x, y, temp);
                break;
            }
            case FX_UNQUEUESPELL: {
                int co = r.next(2) ? players[r.next((int)players.size())] : npcs[r.next((int)npcs.size())];
                world.chars[co].data[CHD_QUEUEDSPELLS] = r.range(0, 0xffff);
                fn = fx_add_effect(type, r.range(0, 5), co, r.range(0, 0xffff), 0);
                break;
            }
            default:
                fn = fx_add_effect(type, dur, x, y, 0);
                break;
            }
            REQUIRE(fn);
            tiles.push_back(m);
        }

        for (int tick = 0; tick < 50; tick++) {
            world.globals->mdday = r.range(1, 5); /* the tombs' "1st", "2nd", ... */
            game().effect_ticker.tick();
            fold_bytes(d, &world.effects[0], sizeof(world.effects[0]) * MAXEFFECT);
            fold_tiles(d, tiles);
            d.add(world.globals->effect_cnt);
        }
    }
    fold_bytes(d, &world.chars[0], sizeof(world.chars[0]) * MAXCHARS);
    fold_bytes(d, &world.items[0], sizeof(world.items[0]) * MAXITEM);

    MESSAGE("effects digest ", d.h);
    CHECK(d.h == 18121902336004281654ULL);
}
