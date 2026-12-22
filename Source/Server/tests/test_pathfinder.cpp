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
#include "fixture.h"
#include "core/itemdrivers.h"
#include "game/npc/driver.h"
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

/* ---- what it finds, on a map of the test's own ---- */

namespace {

constexpr int X = ARENA_X, Y = ARENA_Y;

/* the first step c takes to x1, y1 */
int first_step(Character c, int x1, int y1, int mode = 0, int x2 = 0, int y2 = 0)
{
    globals()->ticker += 2; /* what was out of reach before may be tried again */
    return game().pathfinder.find(c, x1, y1, mode, x2, y2);
}

/* a closed ring of walls around x, y */
void fence(int x, int y, int away, unsigned long long flags = MF_MOVEBLOCK)
{
    for (int d = -away; d <= away; d++) {
        for (auto [dx, dy] : {std::pair{d, -away}, {d, away}, {-away, d}, {away, d}}) {
            Tile::at(x + dx, y + dy)->flags = flags;
        }
    }
}

struct Direction {
    int dx, dy, dir;
};
const Direction eight[] = {{1, 0, DX_RIGHT},     {-1, 0, DX_LEFT},    {0, 1, DX_DOWN},      {0, -1, DX_UP},
                           {1, 1, DX_RIGHTDOWN}, {1, -1, DX_RIGHTUP}, {-1, 1, DX_LEFTDOWN}, {-1, -1, DX_LEFTUP}};

} // namespace

TEST_CASE("pathfinder: on open ground straight there, in each of the eight ways, and nowhere when one is there")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat"});

    for (const Direction &d : eight) {
        INFO("way ", d.dir);
        for (int away : {1, 2, 9}) {
            CHECK(first_step(c, X + away * d.dx, Y + away * d.dy) == d.dir);
        }
    }
    CHECK(first_step(c, X, Y, 1) != 0); /* to stand beside his own tile he has to move */
    for (int n = 0; n < 4; n++) {
        CHECK(first_step(c, X + eight[n].dx, Y + eight[n].dy, 1) == 0); /* beside it already */
    }
}

TEST_CASE("pathfinder: a wall is gone round, a shut place cannot be reached, and a taken tile is no goal")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat"});

    for (int y = Y - 3; y <= Y + 1; y++) { /* open below */
        Tile::at(X + 2, y)->flags = MF_MOVEBLOCK;
    }
    const int step = first_step(c, X + 4, Y);
    const bool down = step == DX_DOWN || step == DX_RIGHTDOWN;
    CHECK(down);
    fence(X + 20, Y, 2);
    CHECK(first_step(c, X + 20, Y) == -1);
    CHECK(first_step(c, X + 20, Y, 1) == -1);
    CHECK(first_step(c, X + 18, Y) == -1);    /* the wall itself */
    CHECK(first_step(c, X + 18, Y, 1) != -1); /* but one can go beside it */
    make_player({.x = X, .y = Y + 5});
    CHECK(first_step(c, X, Y + 5) == -1);
    CHECK(first_step(c, X, Y + 5, 1) == DX_DOWN);
    Tile::at(X, Y - 5)->to_ch = 4711;
    CHECK(first_step(c, X, Y - 5) == -1);
}

TEST_CASE("pathfinder: a corner is not cut: both tiles beside a diagonal step must be free")
{
    for (const Direction &d : eight) {
        if (!d.dx || !d.dy) {
            continue;
        }
        for (int side = 0; side < 2; side++) {
            INFO("way ", d.dir, " side ", side);
            BlankWorld w;
            Character c = make_npc({.name = "Rat"});
            CHECK(first_step(c, X + d.dx, Y + d.dy) == d.dir);
            Tile::at(X + (side ? d.dx : 0), Y + (side ? 0 : d.dy))->flags = MF_MOVEBLOCK;
            const int step = first_step(c, X + d.dx, Y + d.dy);
            CHECK(step != d.dir);
            CHECK(step != -1);
        }
    }
}

TEST_CASE("pathfinder: doors are walked at, other things in the way are not")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat"});

    fence(X, Y, 2);
    Tile::at(X + 2, Y)->flags = 0;
    Item it = make_item({.flags = IF_MOVEBLOCK, .x = X + 2, .y = Y});
    CHECK(first_step(c, X + 6, Y) == -1);
    it->driver = IDR_DOOR;
    CHECK(first_step(c, X + 6, Y) == DX_RIGHT);
    it->driver = 0;
    it->flags = 0;
    CHECK(first_step(c, X + 6, Y) == DX_RIGHT);
}

TEST_CASE("pathfinder: monsters keep out of places not for them, NPCs out of death traps; players go anywhere")
{
    BlankWorld w;
    const struct {
        const char *name;
        int kindred;
        unsigned long long flags;
        bool no_monsters, trap; /* it goes through */
    } rows[] = {{"a player", KIN_MERCENARY, CF_PLAYER, true, true},
                {"a monster", KIN_MONSTER, 0, false, false},
                {"another NPC", KIN_MERCENARY, 0, true, false},
                {"a usurped monster", KIN_MONSTER, CF_USURP, true, true},
                {"a thrall", KIN_MONSTER, CF_THRALL, true, false}};
    Character c = make_npc({.name = "Rat"});

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        c->kindred = r.kindred;
        c->flags = r.flags;
        fence(X, Y, 3, MF_NOMONST);
        CHECK((first_step(c, X + 6, Y) != -1) == r.no_monsters);
        fence(X, Y, 3, MF_DEATHTRAP);
        CHECK((first_step(c, X + 6, Y) != -1) == r.trap);
        fence(X, Y, 3, 0);
    }
}

TEST_CASE("pathfinder: of two goals it goes beside the one it reaches sooner, the second being where the first will be")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat"});

    CHECK(first_step(c, X + 9, Y, 2, X, Y + 3) == DX_DOWN);
    CHECK(first_step(c, X + 3, Y, 2, X, Y + 30) == DX_RIGHT);
    CHECK(first_step(c, X + 9, Y, 2, X, Y + 1) == 0);
    fence(X + 9, Y, 2); /* one of them out of reach: the other */
    CHECK(first_step(c, X + 9, Y, 2, X, Y + 9) == DX_DOWN);
}

TEST_CASE("pathfinder: a turn costs: of two ways as long it keeps the one it faces")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat"});

    for (auto [face, step] : {std::pair{DX_RIGHT, DX_RIGHT}, {DX_RIGHTDOWN, DX_RIGHTDOWN}}) {
        c->dir = (unsigned char)face;
        CHECK(first_step(c, X + 6, Y + 3) == step);
    }
}

TEST_CASE("pathfinder: it looks further when it does not fight, much further for a player, and not without end")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat"});
    /* behind a wall `half` tiles long each way, twelve tiles away */
    auto passes = [&](int half, int goal = X + 12) {
        for (int y = Y - half; y <= Y + half; y++) {
            Tile::at(X + 1, y)->flags = MF_MOVEBLOCK;
        }
        const bool found = first_step(c, goal, Y) != -1;
        for (int y = Y - half; y <= Y + half; y++) {
            Tile::at(X + 1, y)->flags = 0;
        }
        return found;
    };
    auto longest = [&] {
        int half = 0;
        while (half < 100 && passes(half + 1)) {
            half++;
        }
        return half;
    };

    const int calm = longest();
    c->attack_cn = 4711;
    const int fights = longest();
    c->attack_cn = 0;
    c->npc_state.invisible_attack = 1;
    CHECK(longest() == fights);
    c->npc_state.invisible_attack = 0;
    c->flags |= CF_PLAYER;
    const int plays = longest();
    CHECK(fights > 0);
    CHECK(calm > fights);
    CHECK(plays > calm);
    CHECK(plays < 100);
    c->flags &= ~(unsigned long long)CF_PLAYER;
    CHECK(longest() == calm);
    /* the further the goal the more an NPC looks at, but never more than 4096 tiles */
    CHECK(passes(calm + 1, X + 100));
    CHECK(passes(1, X + 510));
    CHECK_FALSE(passes(90, X + 510));
    c->flags |= CF_PLAYER;
    CHECK(passes(90, X + 510));
}

TEST_CASE("pathfinder: a goal it searched for in vain it does not look for again until the next tick")
{
    BlankWorld w;
    Pathfinder &pf = game().pathfinder;
    Character c = make_npc({});
    const int x = ARENA_X + 5, y = ARENA_Y;
    auto shut = [&](bool walls) { /* all around the goal */
                                  for (int dy = -1; dy <= 1; dy++) {
                                      for (int dx = -1; dx <= 1; dx++) {
                                          Tile::at(x + dx, y + dy)->flags = walls && (dx || dy) ? MF_MOVEBLOCK : 0;
                                      }
                                  }
    };

    Tile::at(x, y)->flags = MF_MOVEBLOCK;
    CHECK(pf.find(c, x, y, 0, 0, 0) == -1); /* no goal at all: no search */
    CHECK_FALSE(pf.is_bad_target(x, y));
    shut(true);
    CHECK(pf.find(c, x, y, 0, 0, 0) == -1);
    CHECK(pf.is_bad_target(x, y));
    CHECK_FALSE(pf.is_bad_target(x + 1, y));
    CHECK_FALSE(pf.is_bad_target(x, y + 1));
    shut(false);
    CHECK(pf.find(c, x, y, 0, 0, 0) == -1); /* refused at once */
    globals()->ticker++;
    CHECK_FALSE(pf.is_bad_target(x, y));
    CHECK(pf.find(c, x, y, 0, 0, 0) == DX_RIGHT);
    CHECK(pf.find(c, 0, y, 0, 0, 0) == -1); /* beyond the map: not worth remembering */
    CHECK_FALSE(pf.is_bad_target(0, y));
}

TEST_CASE("pathfinder: nothing beyond the map is a goal")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat", .x = 5, .y = 5});

    for (auto [x, y] : {std::pair{0, 5}, {5, 0}, {MAPX, 5}, {5, MAPY}, {-1, 5}}) {
        INFO(x, ",", y);
        CHECK(first_step(c, x, y) == -1);
        CHECK(first_step(c, x, y, 1) == -1);
    }
    CHECK(first_step(c, 7, 5, 2, -1, 5) == -1);
    CHECK(first_step(c, 7, 5, 2, 5, MAPY) == -1);
    CHECK(first_step(c, 1, 5) == DX_LEFT);
    c->x = 0;
    CHECK(first_step(c, 7, 5) == -1);
}
