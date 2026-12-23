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
 * The weather over the view (game/weather_layer.cpp): a tile's density comes from its
 * zone's fog strength, softened by a tent over the tiles around it; tiles
 * that are not seen have none and do not thin their neighbours.
 */
#include "doctest.h"
#include "interface_doubles.h"

#include "game/weather_layer.h"
#include "game/world_copy.h"

namespace {

cmap *tiles_of_zone(int zone)
{
    static cmap tiles[TILEX * TILEY];

    fresh_world();
    client().world.map = tiles;
    memset(tiles, 0, sizeof(tiles));
    for (int n = 0; n < TILEX * TILEY; n++) {
        tiles[n].ba_sprite = 500;
        tiles[n].zone = (unsigned short)zone;
    }
    return tiles;
}

void fog_strength(int zone, int percent)
{
    std::array<unsigned char, ZE_KINDS> s = {};

    s[ZE_FOG] = (unsigned char)percent;
    client().world.zones.set(zone, s);
}

int at(const WeatherLayer &f, int x, int y)
{
    return f.at(x + y * TILEX);
}

} // namespace

TEST_CASE("fog: no zone with fog, no fog")
{
    cmap *t = tiles_of_zone(0);
    WeatherLayer f{ZE_FOG, 2};

    f.update(client().world.map, client().world.zones);
    CHECK_FALSE(f.any());
    CHECK(at(f, 10, 10) == 0);

    t[5].zone = 3; /* a zone nothing is known about */
    f.update(client().world.map, client().world.zones);
    CHECK_FALSE(f.any());

    std::array<unsigned char, ZE_KINDS> none = {}; /* a zone whose fog lifted */
    client().world.zones.set(3, none);
    f.update(client().world.map, client().world.zones);
    CHECK_FALSE(f.any());
}

TEST_CASE("fog: a whole window in the zone has its strength everywhere, edges and corners too")
{
    tiles_of_zone(1);
    WeatherLayer f{ZE_FOG, 2};

    fog_strength(1, 60);
    f.update(client().world.map, client().world.zones);
    CHECK(f.any());
    CHECK(at(f, 17, 17) == 153); /* 60% of 255 */
    CHECK(at(f, 0, 0) == 153);
    CHECK(at(f, TILEX - 1, TILEY - 1) == 153);
    CHECK(at(f, 0, 20) == 153);

    fog_strength(1, 100);
    f.update(client().world.map, client().world.zones);
    CHECK(at(f, 17, 17) == 255);
    fog_strength(1, 1);
    f.update(client().world.map, client().world.zones);
    CHECK(at(f, 17, 17) == 3);
}

TEST_CASE("fog: it thins out over the two tiles on each side of where the zone ends")
{
    cmap *t = tiles_of_zone(0);
    WeatherLayer f{ZE_FOG, 2};

    for (int y = 0; y < TILEY; y++) {
        for (int x = 0; x < 17; x++) { /* the left half is zone 1 */
            t[x + y * TILEX].zone = 1;
        }
    }
    fog_strength(1, 60);
    f.update(client().world.map, client().world.zones);
    CHECK(at(f, 5, 17) == 153);
    CHECK(at(f, 14, 17) == 153); /* two tiles from the end: still all of it */
    CHECK(at(f, 15, 17) == 136); /* (1+2+3+2 of 9) of 60% */
    CHECK(at(f, 16, 17) == 102); /* the last tile of the zone: 6 of 9 */
    CHECK(at(f, 17, 17) == 51);  /* the first outside: 3 of 9 */
    CHECK(at(f, 18, 17) == 17);  /* 1 of 9 */
    CHECK(at(f, 19, 17) == 0);
    CHECK(at(f, 30, 17) == 0);
    for (int x = 1; x < TILEX; x++) { /* never thicker going away from the zone */
        CHECK(at(f, x, 17) <= at(f, x - 1, 17));
    }
    CHECK(at(f, 16, 0) == at(f, 16, 17)); /* the same on every row, also at the window's top */
}

TEST_CASE("fog: a tile that is not seen has none and does not thin its neighbours")
{
    cmap *t = tiles_of_zone(1);
    WeatherLayer f{ZE_FOG, 2};

    fog_strength(1, 60);
    for (int y = 0; y < TILEY; y++) {
        for (int x = 0; x < 5; x++) {
            t[x + y * TILEX].ba_sprite = SPR_EMPTY;
            t[x + y * TILEX].zone = 0; /* what the server sends for them */
        }
    }
    f.update(client().world.map, client().world.zones);
    CHECK(at(f, 2, 17) == 0);
    CHECK(at(f, 4, 17) == 0);
    CHECK(at(f, 5, 17) == 153); /* next to the unseen: only the seen ones count */
    CHECK(at(f, 6, 17) == 153);
}

TEST_CASE("fog: two zones with different strengths blend where they meet")
{
    cmap *t = tiles_of_zone(1);
    WeatherLayer f{ZE_FOG, 2};

    for (int y = 0; y < TILEY; y++) {
        for (int x = 17; x < TILEX; x++) {
            t[x + y * TILEX].zone = 2;
        }
    }
    fog_strength(1, 100);
    fog_strength(2, 0);
    f.update(client().world.map, client().world.zones);
    CHECK(at(f, 16, 10) == 170); /* 6 of 9 of 100%: 255 * 2/3 */
    CHECK(at(f, 17, 10) == 85);
}

TEST_CASE("fog: each tile keeps its light level, 0 for one not seen")
{
    cmap *t = tiles_of_zone(1);
    WeatherLayer f{ZE_FOG, 2};

    fog_strength(1, 50);
    t[3 + 4 * TILEX].light = 9;
    t[5 + 4 * TILEX].light = 0x1f; /* only the low four bits are a level */
    t[6 + 4 * TILEX].ba_sprite = SPR_EMPTY;
    t[6 + 4 * TILEX].light = 7;
    f.update(client().world.map, client().world.zones);
    CHECK(f.grid().light[3 + 4 * TILEX] == 9);
    CHECK(f.grid().light[5 + 4 * TILEX] == 15);
    CHECK(f.grid().light[6 + 4 * TILEX] == 0);
    CHECK(f.grid().light[4 + 4 * TILEX] == 0);
    CHECK(f.grid().amount[3 + 4 * TILEX] == f.at(3 + 4 * TILEX));
}

TEST_CASE("fog: a roofed tile has none, and the fog thins out at its wall")
{
    cmap *t = tiles_of_zone(1);
    WeatherLayer f{ZE_FOG, 2};

    fog_strength(1, 60);
    for (int y = 0; y < TILEY; y++) {
        for (int x = 20; x < TILEX; x++) { /* a building on the right, inside the zone */
            t[x + y * TILEX].flags |= ROOFED;
        }
    }
    f.update(client().world.map, client().world.zones);
    CHECK(at(f, 17, 17) == 153); /* three tiles from the wall: all of it */
    CHECK(at(f, 18, 17) == 136); /* thinned like at a zone's end */
    CHECK(at(f, 19, 17) == 102); /* the last outdoor tile */
    CHECK(at(f, 20, 17) == 0);   /* inside: none */
    CHECK(at(f, 25, 17) == 0);
    CHECK(at(f, 33, 0) == 0);
}

TEST_CASE("fog: a zone that lets its weather indoors has it on roofed tiles too")
{
    cmap *t = tiles_of_zone(1);
    WeatherLayer f{ZE_FOG, 2};
    std::array<unsigned char, ZE_KINDS> s = {};

    s[ZE_FOG] = 60;
    client().world.zones.set(1, s, true);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].flags |= ROOFED;
    }
    f.update(client().world.map, client().world.zones);
    CHECK(at(f, 17, 17) == 153);
    CHECK(at(f, 25, 17) == 153);
    CHECK(f.grid().sheltered[25 + 17 * TILEX] == 0);

    client().world.zones.set(1, s, false); /* the same zone, not indoors: none */
    f.update(client().world.map, client().world.zones);
    CHECK(at(f, 25, 17) == 0);
    CHECK(f.grid().sheltered[25 + 17 * TILEX] == 255);
}

TEST_CASE("fog: a tile out of the character's line of sight has fog like any other")
{
    cmap *t = tiles_of_zone(1);
    WeatherLayer f{ZE_FOG, 2};

    fog_strength(1, 60);
    for (int y = 0; y < TILEY; y++) {
        for (int x = 0; x < 10; x++) { /* behind a wall: the server sends the ground of outdoor tiles anyway */
            t[x + y * TILEX].flags |= INVIS;
        }
    }
    f.update(client().world.map, client().world.zones);
    CHECK(at(f, 0, 5) == 153);
    CHECK(at(f, 9, 5) == 153);
    CHECK(at(f, 10, 5) == 153);
}

TEST_CASE("fog: the renderer is told which tiles the fog must not touch")
{
    cmap *t = tiles_of_zone(1);
    WeatherLayer f{ZE_FOG, 2};

    fog_strength(1, 60);
    t[3 + 4 * TILEX].flags |= ROOFED;
    t[5 + 4 * TILEX].flags |= INVIS;  /* out of sight is not sheltered */
    t[6 + 4 * TILEX].flags |= STONED; /* another flag: not sheltered */
    f.update(client().world.map, client().world.zones);
    CHECK(f.grid().sheltered[3 + 4 * TILEX] == 255);
    CHECK(f.grid().sheltered[5 + 4 * TILEX] == 0);
    CHECK(f.grid().sheltered[6 + 4 * TILEX] == 0);
    CHECK(f.grid().sheltered[4 + 4 * TILEX] == 0);
}

TEST_CASE("clouds: a zone's cloud cover spreads over a wide tent, and rain makes it heavy cover")
{
    tiles_of_zone(1);
    WeatherLayer clouds{ZE_CLOUDS, 6, true};
    std::array<unsigned char, ZE_KINDS> s = {};

    s[ZE_CLOUDS] = 50;
    client().world.zones.set(1, s);
    clouds.update(client().world.map, client().world.zones);
    CHECK(clouds.any());
    CHECK(at(clouds, 17, 17) == 128); /* 50% */

    s[ZE_RAIN] = 40; /* rain alone would be 40% of cover: the rain and 30% more, 70, is heavier than the clouds */
    client().world.zones.set(1, s);
    clouds.update(client().world.map, client().world.zones);
    CHECK(at(clouds, 17, 17) == 179); /* 70% */

    s[ZE_CLOUDS] = 90;
    client().world.zones.set(1, s);
    clouds.update(client().world.map, client().world.zones);
    CHECK(at(clouds, 17, 17) == 230); /* the clouds are thicker than the rain's cover: 90% */

    s[ZE_CLOUDS] = 0;
    s[ZE_RAIN] = 90; /* more than 100 is 100 */
    client().world.zones.set(1, s);
    clouds.update(client().world.map, client().world.zones);
    CHECK(at(clouds, 17, 17) == 255);

    WeatherLayer rain{ZE_RAIN, 3}; /* the rain itself does not count itself twice */
    rain.update(client().world.map, client().world.zones);
    CHECK(at(rain, 17, 17) == 230);
    WeatherLayer fog{ZE_FOG, 2}; /* and no fog comes of either */
    fog.update(client().world.map, client().world.zones);
    CHECK_FALSE(fog.any());
}

TEST_CASE("clouds: their shade follows the view's daylight, not the light a lamp makes on a tile")
{
    cmap *t = tiles_of_zone(3);
    WeatherLayer clouds(ZE_CLOUDS, 6, true, true), fog(ZE_FOG, 2);
    std::array<unsigned char, ZE_KINDS> s = {};

    s[ZE_CLOUDS] = 60;
    s[ZE_FOG] = 60;
    client().world.zones.set(3, s);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].light = 15; /* night */
        t[n].lamp = 15;
    }
    t[10 + 10 * TILEX].light = 3; /* a street lamp's pool: three bright tiles */
    t[11 + 10 * TILEX].light = 3;
    t[10 + 11 * TILEX].light = 3;
    clouds.update(client().world.map, client().world.zones);
    fog.update(client().world.map, client().world.zones);
    CHECK(clouds.grid().light[10 + 10 * TILEX] == 15); /* under the clouds it is as dark as the night around it */
    CHECK(clouds.grid().light[20 + 20 * TILEX] == 15);
    CHECK(fog.grid().light[10 + 10 * TILEX] == 3); /* the fog is lit by the lamp as before */

    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].light = 1; /* day */
        t[n].lamp = 15;
    }
    t[5 + 5 * TILEX].flags |= ROOFED;
    t[5 + 5 * TILEX].light = 15; /* a dark room does not make it night */
    clouds.update(client().world.map, client().world.zones);
    CHECK(clouds.grid().light[20 + 20 * TILEX] == 1);

    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].light = 8; /* a dull day */
        t[n].lamp = 15;
    }
    t[10 + 10 * TILEX].lamp = 2; /* a lantern lit in it */
    t[11 + 10 * TILEX].lamp = 12;
    clouds.update(client().world.map, client().world.zones);
    CHECK(clouds.grid().light[20 + 20 * TILEX] == 8);
    CHECK(clouds.grid().light[10 + 10 * TILEX] == 15); /* well lit: no shade over it */
    CHECK(clouds.grid().light[11 + 10 * TILEX] == 11); /* a little lit: less shade */
}

TEST_CASE("world: starts without a tile, and each tick moves the count, the animations and the weather on")
{
    fresh_world();
    client().world.tick(); /* before there is a map */
    CHECK(client().world.ticker == 1);

    client().world.start();
    CHECK(client().world.map[0].ba_sprite == SPR_EMPTY);
    CHECK(client().world.map[TILEX * TILEY - 1].ba_sprite == SPR_EMPTY);
    std::array<unsigned char, ZE_KINDS> foggy = {};
    foggy[ZE_FOG] = 100;
    client().world.zones.set(3, foggy);
    for (int n = 0; n < TILEX * TILEY; n++) {
        client().world.map[n].ba_sprite = 500;
        client().world.map[n].zone = 3;
        client().world.map[n].x = client().world.map[n].y = (unsigned short)n;
    }
    CHECK(!client().world.fog.any());
    client().world.tick();
    CHECK(client().world.ticker == 2);
    CHECK(client().world.fog.any());
    CHECK(client().world.map[5].back == 500); /* the picture that is drawn */
    free(&client().world.map[0]);
    fresh_world();
}

TEST_CASE("weather: every tile has the average of the seen tiles round it, the nearer ones weighing more")
{
    cmap *t = tiles_of_zone(0);
    int strength[TILEX * TILEY];

    fog_strength(1, 100);
    fog_strength(2, 35);
    for (int n = 0; n < TILEX * TILEY; n++) { /* a patchwork with holes and roofs */
        const int pick = (n * 7919 + n / TILEX * 31) % 11;

        t[n].zone = (unsigned short)(pick < 4 ? 1 : pick < 7 ? 2 : 0);
        strength[n] = pick < 4 ? 100 : pick < 7 ? 35 : 0;
        if (pick == 1) {
            t[n].flags = ROOFED;
            strength[n] = 0;
        } else if (pick == 5) {
            t[n].ba_sprite = SPR_EMPTY;
            strength[n] = -1;
        }
    }
    for (int radius : {1, 2, 6}) {
        WeatherLayer f{ZE_FOG, radius};
        int wrong = 0;

        f.update(client().world.map, client().world.zones);
        const unsigned int version = f.grid().version;
        for (int n = 0; n < TILEX * TILEY; n++) {
            int sum = 0, weights = 0;

            for (int dy = -radius; dy <= radius; dy++) {
                for (int dx = -radius; dx <= radius; dx++) {
                    const int x = n % TILEX + dx, y = n / TILEX + dy;

                    if (x >= 0 && x < TILEX && y >= 0 && y < TILEY && strength[x + y * TILEX] >= 0) {
                        const int weight = (radius + 1 - abs(dx)) * (radius + 1 - abs(dy));

                        sum += strength[x + y * TILEX] * weight;
                        weights += weight;
                    }
                }
            }
            const bool dry = strength[n] < 0 || (t[n].flags & ROOFED);
            const int average = weights ? (sum * 255 + weights * 50) / (weights * 100) : 0;

            wrong += f.at(n) != (dry ? 0 : average);
        }
        CHECK(wrong == 0);
        f.update(client().world.map, client().world.zones);
        CHECK(f.grid().version != version); /* the renderer makes its picture of it again */
    }
}
