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
 * The pathfinder (game/world/path.h): a search's answer depends only on the map,
 * the character and the target, never on the searches before it. The
 * start node is the pool's first node in every search; astar() clears its
 * links. (It once kept the previous search's; no search could reach them:
 * the start tile holds the searcher, so it is never entered again, and
 * nothing else links to it. The searches here include searchers facing no
 * direction and off their tile.)
 */
#include "testutil.h"

#include "core/server.h"
#include "game/world/path.h"
#include "characterize.h"
#include "app/app.h"

TEST_CASE("pathfinder: every search answers as a fresh pathfinder would")
{
    OpenWorld w;
    std::vector<int> npcs = chars_where(is_npc, 400);
    REQUIRE(npcs.size() > 100);

    Pathfinder reused;
    reused.init();
    Rng r(3);
    int searches = 0, found = 0;
    for (int round = 0; round < 3000; round++) {
        Character c(npcs[r.next((int)npcs.size())]);
        if (c->x < 20 || c->y < 20 || c->x >= MAPX - 20 || c->y >= MAPY - 20) {
            continue;
        }
        int x1 = c->x + r.range(-15, 15), y1 = c->y + r.range(-15, 15);
        int x2 = c->x + r.range(-15, 15), y2 = c->y + r.range(-15, 15);
        int mode = r.next(4);
        int old_dir = c->dir;
        int m = c->x + c->y * MAPX;
        unsigned int old_ch = world.map[m].ch;
        if (r.next(4) == 0) {
            c->dir = 0;
            world.map[m].ch = 0;
        }
        globals()->ticker += 2; /* no bad target left from an earlier search */

        Pathfinder fresh;
        fresh.init();
        int want = fresh.find(c, x1, y1, mode, x2, y2);
        int got = reused.find(c, x1, y1, mode, x2, y2);
        CAPTURE(round);
        CAPTURE(c.nr());
        CAPTURE(mode);
        CHECK(got == want);
        c->dir = old_dir;
        world.map[m].ch = old_ch;
        searches++;
        found += want != -1;
    }
    CHECK(searches > 2000);
    CHECK(found > 1000);
}

/* a click across the 64x64 window (up to 32 tiles) needs a bigger search
   budget than the old 17-tile view did: a played character gets one, an
   NPC keeps the legacy budget */
TEST_CASE("pathfinder: a played character finds long paths an NPC's budget gives up on")
{
    OpenWorld w;
    std::vector<int> npcs = chars_where(is_npc, 400);
    REQUIRE(npcs.size() > 100);

    Pathfinder p;
    p.init();
    Rng r(5);
    int npc_found = 0, played_found = 0, searches = 0;
    for (int round = 0; round < 3000; round++) {
        Character c(npcs[r.next((int)npcs.size())]);
        if (c->x < 40 || c->y < 40 || c->x >= MAPX - 40 || c->y >= MAPY - 40) {
            continue;
        }
        int x1 = c->x + r.range(-32, 32), y1 = c->y + r.range(-32, 32);
        if (std::max(abs(x1 - c->x), abs(y1 - c->y)) < 20) {
            continue;
        }
        globals()->ticker += 2;
        npc_found += p.find(c, x1, y1, 0, 0, 0) != -1;
        globals()->ticker += 2;
        auto flags = c->flags;
        c->flags |= CF_PLAYER;
        played_found += p.find(c, x1, y1, 0, 0, 0) != -1;
        c->flags = flags;
        searches++;
    }
    CHECK(searches > 500);
    CHECK(played_found > npc_found * 3 / 2);
}

/* sight_scale 2 doubles gameplay sight: a character 20-28 tiles away is
   never seen at scale 1 (the map's rings end at 15) and often seen at 2 */
TEST_CASE("sight: sight_scale 2 sees characters twice as far")
{
    OpenWorld w;
    std::vector<int> npcs = chars_where(is_npc, 600);
    REQUIRE(npcs.size() > 100);
    globals()->dlight = 255;

    int seen[3] = {0, 0, 0};
    for (int scale = 1; scale <= 2; scale++) {
        TempDir d;
        Cwd here(d.path);
        write_file("server.conf", scale == 2 ? "sight_scale = 2\n" : "sight_scale = 1\n");
        app().config.load("server.conf");
        game().visibility.init();
        CHECK(game().visibility.scale() == scale);

        for (size_t i = 0; i < npcs.size(); i++) {
            Character c(npcs[i]);
            c->skill[SK_PERCEPT][ST_TOTAL] = 250; /* far-sighted: only the map and the scaled distance limit it */
            for (size_t j = i + 1; j < npcs.size() && j < i + 40; j++) {
                Character co(npcs[j]);
                int dist = std::max(abs(c->x - co->x), abs(c->y - co->y));
                if (dist >= 20 && dist <= 28 && c.sees(co)) {
                    seen[scale]++;
                }
            }
        }
    }
    CHECK(seen[1] == 0);
    CHECK(seen[2] > 0);
}
