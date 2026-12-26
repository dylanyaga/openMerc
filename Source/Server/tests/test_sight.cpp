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
 * Light and sight: how far one can see or go from a tile and what stands in
 * the way (game/world/visibility.cpp), who makes out whom and which items
 * (game/world/sight.cpp), and the light of lamps and of the day on the map
 * (game/world/map.cpp).
 */
#include "testutil.h"

#include <stdlib.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "core/server.h"
#include "Common/itemdrivers.h"
#include "app/game.h"
#include "game/items/item_data.h"

#include "fixture.h"

namespace {

constexpr int X = ARENA_X, Y = ARENA_Y;

/* the ring a tile is on: 1 for the eight around, and so on */
int ring(int dx, int dy)
{
    return std::max(abs(dx), abs(dy));
}

/* one way to ask: 0 what a character sees, 1 what can be seen from a tile, 2 where one can go */
int ask_map(int how, Character c, int tx, int ty)
{
    Visibility &v = game().visibility;

    return how == 0   ? v.can_see(c, X, Y, tx, ty, 15)
           : how == 1 ? v.can_see_from(X, Y, tx, ty, 15)
                      : v.can_go(X, Y, tx, ty);
}

/* every way to ask forgets what it knew */
void forget()
{
    game().visibility.reset_go(X, Y);
}

} // namespace

/* ---- how far ---- */

TEST_CASE("sight and ways: on open ground everything up to sixteen tiles, told by how many rings away")
{
    BlankWorld w;
    Character c = make_player({});

    for (int how = 0; how < 3; how++) {
        INFO("way ", how);
        forget();
        for (int dy = -17; dy <= 17; dy++) {
            for (int dx = -17; dx <= 17; dx++) {
                const int r = ring(dx, dy), got = ask_map(how, c, X + dx, Y + dy);
                if (got != (r > 16 ? 0 : r ? r : 2)) { /* (its own tile counts as the second ring: legacy) */
                    INFO("tile ", dx, ",", dy);
                    CHECK(got == (r > 16 ? 0 : r ? r : 2));
                }
            }
        }
    }
    CHECK(game().visibility.can_see(c, X, Y, X + 3, Y, 15) == 3);
    forget();
    CHECK(game().visibility.can_see(Character(), X, Y, X + 3, Y, 15) == 3); /* nobody in particular: from the tile */
}

TEST_CASE("sight and ways: nothing farther than sixteen tiles away, however far one asks")
{
    BlankWorld w;
    Character c = make_player({});

    for (int how = 0; how < 3; how++) {
        INFO("way ", how);
        forget();
        for (int dy = -40; dy <= 40; dy++) {
            for (int dx = -40; dx <= 40; dx++) {
                if (ring(dx, dy) > 16 && ask_map(how, c, X + dx, Y + dy) != 0) {
                    INFO("tile ", dx, ",", dy);
                    CHECK(ask_map(how, c, X + dx, Y + dy) == 0);
                }
            }
        }
    }
}

TEST_CASE("sight and ways: a wall is seen but not what is behind it; walls to the eye and walls to the feet are two "
          "things")
{
    BlankWorld w;
    Character c = make_player({});
    const struct {
        const char *name;
        unsigned long long tile, item;
        bool sight, way;
    } rows[] = {{"nothing", 0, 0, false, false},
                {"a wall to the eye", MF_SIGHTBLOCK, 0, true, false},
                {"a wall to the feet", MF_MOVEBLOCK, 0, false, true},
                {"a thing in sight", 0, IF_SIGHTBLOCK, true, false},
                {"a thing in the way", 0, IF_MOVEBLOCK, false, true},
                {"no place for monsters", MF_NOMONST, 0, false, false}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        std::vector<Item> things;
        for (int y = Y - 20; y <= Y + 20; y++) { /* from one end to the other, three tiles away */
            Tile::at(X + 3, y)->flags = r.tile;
            if (r.item) {
                things.push_back(make_item({.flags = r.item, .x = X + 3, .y = y}));
            }
        }
        for (int how = 0; how < 3; how++) {
            INFO("way ", how);
            const bool blocked = how == 2 ? r.way : r.sight;
            forget();
            CHECK(ask_map(how, c, X + 2, Y) != 0);
            CHECK(ask_map(how, c, X + 3, Y) != 0); /* the wall itself */
            CHECK((ask_map(how, c, X + 4, Y) == 0) == blocked);
            CHECK((ask_map(how, c, X + 6, Y + 2) == 0) == blocked);
        }
        for (int y = Y - 20; y <= Y + 20; y++) {
            Tile::at(X + 3, y)->flags = 0;
            Tile::at(X + 3, y)->it = 0;
        }
        for (Item it : things) {
            it->used = USE_EMPTY;
        }
    }
}

TEST_CASE(
        "sight and ways: monsters do not look into places not for them, unless a god drives them or a player owns them")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat"});

    for (int y = Y - 20; y <= Y + 20; y++) {
        Tile::at(X + 3, y)->flags = MF_NOMONST;
    }
    for (bool monster : {false, true}) {
        for (unsigned long long flag : {0ull, (unsigned long long)CF_USURP, (unsigned long long)CF_THRALL}) {
            INFO("monster ", monster, " flag ", flag);
            c->kindred = (int)(monster ? KIN_MONSTER : KIN_MERCENARY);
            c->flags = flag;
            forget();
            CHECK((ask_map(0, c, X + 5, Y) == 0) == (monster && !flag));
        }
    }
}

TEST_CASE("sight and ways: one looks round a pillar, but not round a corner")
{
    BlankWorld w;
    Character c = make_player({});

    Tile::at(X + 2, Y)->flags = MF_SIGHTBLOCK | MF_MOVEBLOCK;
    for (int how = 0; how < 3; how++) {
        CHECK(ask_map(how, c, X + 4, Y) != 0);
    }
    /* a room with a door in its corner: what is beside the wall outside cannot be reached going outward only */
    for (int d = -2; d <= 2; d++) {
        for (auto [dx, dy] : {std::pair{d, -2}, {d, 2}, {-2, d}, {2, d}}) {
            Tile::at(X + dx, Y + dy)->flags = MF_SIGHTBLOCK | MF_MOVEBLOCK;
        }
    }
    Tile::at(X + 2, Y + 2)->flags = 0;
    for (int how = 0; how < 3; how++) {
        INFO("way ", how);
        forget();
        CHECK(ask_map(how, c, X + 5, Y + 5) != 0);
        CHECK(ask_map(how, c, X + 5, Y - 5) == 0);
        CHECK(ask_map(how, c, X - 5, Y) == 0);
    }
}

TEST_CASE("sight and ways: the outermost row and column of the map are no ground")
{
    BlankWorld w;
    Visibility &v = game().visibility;

    CHECK(v.can_go(3, 3, 1, 3) != 0);
    CHECK(v.can_go(3, 3, 0, 3) != 0); /* beside the last tile, like a wall */
    CHECK(v.can_see_from(3, 3, 0, 3, 15) != 0);
    CHECK(v.can_go(MAPX - 4, MAPY - 4, MAPX - 1, MAPY - 1) != 0);
}

TEST_CASE("sight and ways: what a character saw from a tile is remembered until it moves or something changes near it")
{
    BlankWorld w;
    Character c = make_player({});
    Visibility &v = game().visibility;
    auto wall = [&](bool there) {
        for (int y = Y - 20; y <= Y + 20; y++) {
            Tile::at(X + 3, y)->flags = there ? MF_SIGHTBLOCK : 0;
        }
    };
    auto sees = [&] {
        return v.can_see(c, X, Y, X + 5, Y, 15) != 0;
    };

    CHECK(sees());
    const int hits = v.hits(), misses = v.misses();
    wall(true);
    CHECK(sees());
    CHECK(v.hits() == hits + 1);
    CHECK(v.misses() == misses);
    CHECK(v.can_see(c, X, Y + 1, X + 5, Y, 15) == 0); /* from the next tile it looks again */
    CHECK(v.misses() == misses + 1);
    CHECK_FALSE(sees());

    for (auto [distance, notices] : {std::pair{0, true}, {17, true}, {18, true}, {19, false}}) {
        INFO("something changes ", distance, " tiles away");
        wall(false);
        v.reset_go(X, Y);
        CHECK(sees());
        wall(true);
        v.reset_go(X + distance, Y);
        CHECK(sees() == !notices);
        v.reset_go(X, Y);
    }
}

TEST_CASE(
        "sight and ways: asked from the same tile, sight is never answered with the way there, nor the way with sight")
{
    BlankWorld w;
    Character c = make_player({});
    Visibility &v = game().visibility;

    for (int y = Y - 20; y <= Y + 20; y++) {
        Tile::at(X + 3, y)->flags = MF_SIGHTBLOCK;
    }
    v.reset_go(X, Y);
    CHECK(v.can_go(X, Y, X + 5, Y) != 0);
    CHECK(v.can_see_from(X, Y, X + 5, Y, 15) == 0);
    CHECK(v.can_go(X, Y, X + 5, Y) != 0);
    CHECK(v.can_see(c, X, Y, X + 5, Y, 15) == 0);
    CHECK(v.can_go(X, Y, X + 5, Y) != 0);

    /* nor sight for somebody who looks far with that of one who does not */
    CHECK(v.can_see_from(X, Y, X - 12, Y, 5) == 0);
    CHECK(v.can_see_from(X, Y, X - 12, Y, 15) != 0);

    /* another tile is another one if only its row differs, or only its column */
    CHECK(v.can_go(X, Y + 1, X, Y + 2) == 1);
    CHECK(v.can_go(X, Y, X, Y + 2) == 2);
    CHECK(v.can_go(X - 1, Y, X, Y) == 1);
}

/* ---- who sees whom ---- */

namespace {

/* one who looks and one to be seen, in full light, with nothing but what a case gives them */
struct Look {
    BlankWorld w;
    Character c = make_player({.name = "Ann"});
    Character co = make_player({.name = "Bob", .x = X + 10, .y = Y});

    Look()
    {
        for (Character who : {c, co}) {
            who->skill[SK_PERCEPT][ST_TOTAL] = 10; /* enough to use all the light */
            who->skill[SK_STEALTH][ST_TOTAL] = 0;
            who->mode = 0;
        }
    }
    void at(int dx, int dy)
    {
        game().map.remove(co);
        co->x = co->tox = (short)(X + dx);
        co->y = co->toy = (short)(Y + dy);
        Tile::at(X + dx, Y + dy)->ch = (unsigned)co.nr();
    }
};

/* the light on a tile while the day gives none */
void only_light(int x, int y, int light)
{
    globals()->dlight = 0;
    Tile::at(x, y)->light = (short)light;
}

} // namespace

TEST_CASE("seeing somebody: worse with the square of the distance, better with twice the perception, not beyond 200")
{
    Look l;

    CHECK(l.c.sees(l.co) == 100 - 20);
    CHECK(l.c.sees(l.c) == 1);
    l.at(6, 8);
    CHECK(l.c.sees(l.co) == 80);
    l.at(3, 2);
    CHECK(l.c.sees(l.co) == 1); /* 13 - 20: clearly */
    for (auto [perception, sees] : {std::pair{12, 201 - 201 + 0}, {13, 225 - 26}, {60, 105}, {112, 1}, {113, 1}}) {
        INFO("perception ", perception);
        l.at(15, 0);
        l.c->skill[SK_PERCEPT][ST_TOTAL] = (unsigned char)perception;
        CHECK(l.c.sees(l.co) == sees);
    }
}

TEST_CASE("seeing somebody: not farther than his sight goes, however good his perception")
{
    Look l;

    l.c->skill[SK_PERCEPT][ST_TOTAL] = 250;
    l.at(16, 0);
    CHECK(l.c.sees(l.co) != 0);
    for (int away : {-26, -25, -24, 24, 25, 26}) {
        INFO("away ", away);
        l.at(away, 0);
        CHECK(l.c.sees(l.co) == 0);
        l.at(0, away);
        CHECK(l.c.sees(l.co) == 0);
    }
}

TEST_CASE("seeing somebody: who has stealth is harder to see, the slower he goes the more")
{
    Look l;

    for (auto [mode, full] : {std::pair{0, 20}, {1, 50}, {2, 100}}) {
        INFO("mode ", mode);
        l.co->mode = (unsigned char)mode;
        for (int stealth : {0, full / 2, full, full + full / 5 + 1}) {
            INFO("stealth ", stealth);
            l.co->skill[SK_STEALTH][ST_TOTAL] = (unsigned char)stealth;
            const int d = 100 * (stealth + full) / full - 20;
            CHECK(l.c.sees(l.co) == (d > 200 ? 0 : d));
        }
    }
}

TEST_CASE(
        "seeing somebody: the less light falls on him the worse; from 64 on it is enough, in the dark nothing is seen")
{
    Look l;

    for (auto [light, more] : {std::pair{64, 0}, {200, 0}, {63, 2}, {24, 80}, {5, 118}, {4, 120}}) {
        INFO("light ", light);
        only_light(X + 10, Y, light);
        CHECK(l.c.sees(l.co) == 80 + more);
    }
    only_light(X + 10, Y, 0);
    CHECK(l.c.sees(l.co) == 0);
    l.c->flags |= CF_INFRARED;
    CHECK(l.c.sees(l.co) == 80); /* infravision needs none */
    l.c->flags &= ~(unsigned long long)CF_INFRARED;
    globals()->dlight = 64; /* the day's light counts when it is brighter than the lamps' */
    CHECK(l.c.sees(l.co) == 80);
    Tile::at(X + 10, Y)->flags |= MF_INDOORS;
    CHECK(l.c.sees(l.co) == 0);
}

TEST_CASE("seeing somebody: right beside him one always makes him out, if there is any light")
{
    Look l;

    only_light(X + 1, Y + 1, 1);
    l.at(1, 1);
    CHECK(l.c.sees(l.co) == 70);
    only_light(X + 2, Y, 1);
    l.at(2, 0);
    CHECK(l.c.sees(l.co) == 4 - 20 + 126); /* two tiles away he does not */
    only_light(X + 1, Y + 1, 0);
    l.at(1, 1);
    CHECK(l.c.sees(l.co) == 0);
}

TEST_CASE("seeing somebody: not one who is gone, a body, behind a wall, or unseen by those below him")
{
    Look l;

    l.co->used = USE_NONACTIVE;
    CHECK(l.c.sees(l.co) == 0);
    l.co->used = USE_ACTIVE;
    l.co->flags |= CF_BODY;
    CHECK(l.c.sees(l.co) == 0);
    l.co->flags &= ~(unsigned long long)CF_BODY;
    CHECK(l.c.sees(l.co) == 80);

    const unsigned long long ranks[] = {0, CF_STAFF, CF_IMP, CF_GOD, CF_GREATERINV};
    for (size_t looks = 0; looks < std::size(ranks); looks++) {
        for (size_t hides = 0; hides < std::size(ranks); hides++) {
            INFO("rank ", looks, " looks for rank ", hides);
            l.c->flags = CF_PLAYER | ranks[looks];
            l.co->flags = CF_PLAYER | CF_INVISIBLE | ranks[hides];
            CHECK((l.c.sees(l.co) != 0) == (looks >= hides));
        }
    }
    l.co->flags = CF_PLAYER;
    for (int y = Y - 20; y <= Y + 20; y++) {
        Tile::at(X + 3, y)->flags = MF_SIGHTBLOCK;
    }
    forget();
    CHECK(l.c.sees(l.co) == 0);
}

TEST_CASE("seeing an item: fifty harder than a character, light counts more, and hidden things are harder still")
{
    Look l;
    Item it = make_item({.x = X + 10, .y = Y + 1});

    CHECK(l.c.sees(it) == 101 + 50 - 20);
    only_light(X + 10, Y + 1, 54);
    CHECK(l.c.sees(it) == 131 + 30);
    only_light(X + 10, Y + 1, 40);
    CHECK(l.c.sees(it) == 0); /* 131 + 72 */
    l.c->flags |= CF_INFRARED;
    CHECK(l.c.sees(it) == 131);
    l.c->flags &= ~(unsigned long long)CF_INFRARED;
    only_light(X + 10, Y + 1, 0);
    CHECK(l.c.sees(it) == 0);
    globals()->dlight = 255;
    it->flags |= IF_HIDDEN;
    for (auto [difficulty, sees] : {std::pair{0, 131}, {69, 200}, {70, 0}}) {
        INFO("difficulty ", difficulty);
        HiddenData(it).set_difficulty((unsigned)difficulty);
        CHECK(l.c.sees(it) == sees);
    }
    it->flags &= ~(unsigned long long)IF_HIDDEN;
    it->used = USE_EMPTY;
    CHECK(l.c.sees(it) == 0);
    it->used = USE_ACTIVE;
    l.c->skill[SK_PERCEPT][ST_TOTAL] = 100;
    CHECK(l.c.sees(it) == 1);
    for (int y = Y - 20; y <= Y + 20; y++) {
        Tile::at(X + 3, y)->flags = MF_SIGHTBLOCK;
    }
    forget();
    CHECK(l.c.sees(it) == 0);
}

TEST_CASE("seeing an item: right beside it one makes it out with any light, unless it is hidden")
{
    Look l;
    Item it = make_item({.x = X + 1, .y = Y + 1});

    only_light(X + 1, Y + 1, 1);
    CHECK(l.c.sees(it) == 200); /* 2 + 50 - 20 + 189 is more */
    Item beside = make_item({.x = X + 1, .y = Y});
    only_light(X + 1, Y, 6);
    l.c->skill[SK_PERCEPT][ST_TOTAL] = 12;
    CHECK(l.c.sees(beside) == 200); /* 1 + 50 - 24 + 174: one too much */
    l.c->skill[SK_PERCEPT][ST_TOTAL] = 10;
    it->flags |= IF_HIDDEN;
    CHECK(l.c.sees(it) == 0);
}

TEST_CASE(
        "the light one makes out: all of it from ten points of perception on, less below; a sharp eye sees in the dark")
{
    Look l;
    const struct {
        int perception, light;
        bool infrared;
        int seen;
    } rows[] = {{10, 40, false, 40},   {5, 40, false, 20},    {1, 40, false, 4},  {200, 40, false, 40},
                {10, 255, false, 255}, {10, 300, false, 255}, {150, 0, false, 0}, {151, 0, false, 1},
                {10, 0, true, 5},      {10, 4, true, 5},      {10, 6, true, 6}};

    for (const auto &r : rows) {
        INFO("perception ", r.perception, " light ", r.light, " infrared ", r.infrared);
        l.c->skill[SK_PERCEPT][ST_TOTAL] = (unsigned char)r.perception;
        l.c->flags = r.infrared ? l.c->flags | CF_INFRARED : l.c->flags & ~(unsigned long long)CF_INFRARED;
        CHECK(l.c.light_seen(r.light) == r.seen);
    }
}

/* ---- the light on the map ---- */

namespace {

int light_at(int x, int y)
{
    return Tile::at(x, y)->light;
}

/* the light of every tile around x, y */
std::vector<int> lights(int x, int y)
{
    std::vector<int> v;

    for (int yy = std::max(0, y - 12); yy <= std::min(MAPY - 1, y + 12); yy++) {
        for (int xx = std::max(0, x - 12); xx <= std::min(MAPX - 1, x + 12); xx++) {
            v.push_back(light_at(xx, yy));
        }
    }
    return v;
}

} // namespace

TEST_CASE("a light: full on its own tile, less with the way to the others, within ten tiles; taken away it leaves "
          "nothing")
{
    BlankWorld w;
    const std::vector<int> dark = lights(X, Y);

    game().map.add_light(X, Y, 200);
    for (int dy = -12; dy <= 12; dy++) {
        for (int dx = -12; dx <= 12; dx++) {
            const bool lit = dx * dx + dy * dy <= LIGHTDIST * LIGHTDIST + 1;
            const int want = !dx && !dy ? 200 : lit ? 200 / (ring(dx, dy) * (abs(dx) + abs(dy))) : 0;
            if (light_at(X + dx, Y + dy) != want) {
                INFO("tile ", dx, ",", dy);
                CHECK(light_at(X + dx, Y + dy) == want);
            }
        }
    }
    CHECK(light_at(X + 10, Y) == 2);
    game().map.add_light(X, Y, -200);
    CHECK(lights(X, Y) == dark);
    game().map.add_light(X, Y, -200); /* no tile gets darker than dark */
    CHECK(lights(X, Y) == dark);
}

TEST_CASE("a light: beside a table or water it goes as it came, whatever asked for a way there in between")
{
    BlankWorld w;

    for (int dy = -12; dy <= 12; dy++) { /* seen across, not walked across */
        Tile::at(X + 2, Y + dy)->flags = MF_MOVEBLOCK;
    }
    game().visibility.reset_go(X, Y);
    const std::vector<int> dark = lights(X, Y);

    game().map.add_light(X, Y, 200);
    game().visibility.can_go(X, Y, X + 1, Y);
    game().map.add_light(X, Y, -200);
    CHECK(lights(X, Y) == dark);
}

TEST_CASE("a light: not behind a wall, and at the map's corners too")
{
    BlankWorld w;

    for (int y = Y - 20; y <= Y + 20; y++) {
        Tile::at(X + 3, y)->flags = MF_SIGHTBLOCK;
    }
    game().map.add_light(X, Y, 200);
    CHECK(light_at(X + 3, Y) > 0);
    CHECK(light_at(X + 4, Y) == 0);
    CHECK(light_at(X - 4, Y) > 0);
    for (auto [x, y] : {std::pair{1, 1}, {MAPX - 2, MAPY - 2}}) {
        INFO("at ", x, ",", y);
        const std::vector<int> dark = lights(x, y);
        game().map.add_light(x, y, 200);
        CHECK(light_at(x, y) == 200);
        CHECK(light_at(x == 1 ? 2 : x - 1, y) == 200);
        game().map.add_light(x, y, -200);
        CHECK(lights(x, y) == dark);
    }
}

TEST_CASE("daylight: outdoors all of it, indoors the share that falls in from the nearest open tile in sight")
{
    BlankWorld w;
    auto share = [&](int x, int y) {
        game().map.compute_daylight(x, y);
        return (int)Tile::at(x, y)->dlight;
    };

    for (int y = Y - 15; y <= Y + 15; y++) { /* a hall, open to the right */
        for (int x = X - 25; x <= X; x++) {
            Tile::at(x, y)->flags = MF_INDOORS;
        }
    }
    CHECK(share(X, Y) == 256);
    CHECK(share(X - 1, Y) == 256 / (2 * 2));
    CHECK(share(X - 2, Y) == 256 / (3 * 3));
    CHECK(share(X - 9, Y) == 256 / (10 * 10));
    CHECK(share(X - 10, Y) == 0);
    for (int x = X + 1; x <= X + 15; x++) { /* one open tile left, ten rows down */
        for (int y = Y - 15; y <= Y + 15; y++) {
            Tile::at(x, y)->flags = MF_INDOORS;
        }
    }
    Tile::at(X + 1, Y + 10)->flags = 0;
    CHECK(share(X, Y) == 256 / (11 * 11)); /* ten down and one aside is the furthest */
    CHECK(share(X - 1, Y) == 0);
    for (int x = X + 1; x <= X + 15; x++) {
        for (int y = Y - 15; y <= Y + 15; y++) {
            Tile::at(x, y)->flags = 0;
        }
    }
    CHECK(share(X - 1, Y) == 256 / (2 * 2)); /* open again, until a wall is put up */
    for (int y = Y - 12; y <= Y + 12; y++) {
        Tile::at(X, y)->flags |= MF_SIGHTBLOCK;
    }
    forget();
    CHECK(share(X - 1, Y) == 0);

    Tile in = Tile::at(X - 1, Y), out = Tile::at(X + 5, Y);
    in->dlight = 64;
    out->dlight = 0;
    globals()->dlight = 200;
    CHECK(in.daylight() == 50);
    CHECK(out.daylight() == 200);
}

TEST_CASE(
        "relighting: every light around is taken away and put back: things on and off, characters, and the day indoors")
{
    BlankWorld w;
    Item on = make_item({.x = X + 2, .y = Y}), off = make_item({.x = X, .y = Y + 3});
    Character c = make_player({.x = X - 4, .y = Y});

    on->active = 1;
    on->light[1] = 100;
    on->light[0] = 7;
    off->light[0] = 80;
    off->light[1] = 7;
    c->light = 60;
    Tile::at(X + 1, Y + 1)->flags = MF_INDOORS;
    game().map.add_light(X + 2, Y, 100);
    game().map.add_light(X, Y + 3, 80);
    game().map.add_light(X - 4, Y, 60);
    const std::vector<int> lit = lights(X, Y);

    game().map.remove_lights(X, Y);
    CHECK(lights(X, Y) == std::vector<int>(lit.size(), 0));
    CHECK(Tile::at(X + 1, Y + 1)->dlight == 0);
    game().map.add_lights(X, Y);
    CHECK(lights(X, Y) == lit);
    CHECK(Tile::at(X + 1, Y + 1)->dlight == 256);
}

TEST_CASE("relighting: a square of ten tiles each way, up to the second row and column from the edge")
{
    BlankWorld w;

    for (auto [dx, dy, near] : {std::tuple{10, 0, true},
                                {11, 0, false},
                                {-10, 0, true},
                                {-11, 0, false},
                                {0, 10, true},
                                {0, 11, false},
                                {0, -10, true},
                                {0, -11, false}}) {
        INFO("lamp at ", dx, ",", dy);
        Item lamp = make_item({.x = X + dx, .y = Y + dy});
        lamp->light[0] = 50;
        game().map.add_lights(X, Y);
        CHECK((light_at(X + dx, Y + dy) == 50) == near);
        game().map.remove_lights(X, Y);
        CHECK(light_at(X + dx, Y + dy) == 0);
        Tile::at(X + dx, Y + dy)->it = 0;
        lamp->used = USE_EMPTY;
    }
    for (auto [x, relit] : {std::pair{1, true}, {MAPX - 3, true}, {MAPX - 2, false}, {0, false}}) {
        INFO("lamp in column ", x);
        Item lamp = make_item({.x = X, .y = Y});
        Tile::at(X, Y)->it = 0;
        Tile::at(x, Y)->it = (unsigned)lamp.nr();
        lamp->light[0] = 50;
        game().map.add_lights(x < X ? 3 : MAPX - 4, Y);
        CHECK((light_at(x, Y) >= 50) == relit);
        game().map.remove_lights(x < X ? 3 : MAPX - 4, Y);
        Tile::at(x, Y)->it = 0;
        lamp->used = USE_EMPTY;
    }
    for (auto [y, relit] : {std::pair{1, true}, {MAPY - 3, true}, {MAPY - 2, false}, {0, false}}) {
        INFO("lamp in row ", y);
        Item lamp = make_item({.x = X, .y = Y});
        Tile::at(X, Y)->it = 0;
        Tile::at(X, y)->it = (unsigned)lamp.nr();
        lamp->light[0] = 50;
        game().map.add_lights(X, y < Y ? 3 : MAPY - 4);
        CHECK((light_at(X, y) >= 50) == relit);
        game().map.remove_lights(X, y < Y ? 3 : MAPY - 4);
        Tile::at(X, y)->it = 0;
        lamp->used = USE_EMPTY;
    }
}
