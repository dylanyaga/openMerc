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
 * The tiles' animation (game/tile_animation.cpp): one server tick over a map
 * where every character status, item status, speed and sprite turns up, run
 * for 40 ticks of the animation clock. Everything a tick leaves in the tiles
 * (the three sprites it picks, the offsets, the animation steps) is folded
 * into digests; they were recorded on the code before ClientMap and the tile
 * handle (build with -DOLD_ENGINE with engine.cpp's old tick code as old_engine_tick to check).
 */
#include "doctest.h"
#include "interface_doubles.h"

#include <cstdint>

#include "game/world_copy.h"

#ifdef OLD_ENGINE
void old_engine_tick(void);
static void tick_all(void)
{
    old_engine_tick();
}
#else
static void tick_all(void)
{
    client().world.ticker++;
    client().world.map.tick();
}
#endif

namespace {

struct Digest {
    uint64_t h = 1469598103934665603ull;
    void add(long long v)
    {
        for (int i = 0; i < 8; i++) {
            h = (h ^ (unsigned char)(v >> (8 * i))) * 1099511628211ull;
        }
    }
};

uint64_t run(int sprite_kind, int ticks)
{
    static struct cmap tiles[TILEX * TILEY];
    uint32_t r = 987654u + (uint32_t)sprite_kind;
    auto next = [&r](int n) {
        r = r * 1103515245u + 12345u;
        return (int)((r >> 16) % n);
    };
    client().world = WorldCopy{};
    client().world.map = tiles;
    for (int n = 0; n < TILEX * TILEY; n++) {
        memset(&tiles[n], 0, sizeof(tiles[n]));
        tiles[n].ba_sprite = (short)(1000 + n);
        tiles[n].ch_status = (unsigned char)next(256);
        tiles[n].ch_speed = (unsigned char)next(20);
        tiles[n].ch_stat_off = (unsigned char)next(11);
        tiles[n].ch_sprite = (unsigned short)(next(4) ? 0 : (sprite_kind ? 22480 : 1000 + next(500)));
        if (n % 3 == 0 && !tiles[n].ch_sprite) {
            tiles[n].ch_sprite = 22480;
        }
        tiles[n].ch_nr = (unsigned short)next(500);
        tiles[n].flags = next(4) ? 0 : (next(2) ? STUNNED : 0xffffffffu);
        tiles[n].it_status = (unsigned char)next(40);
        tiles[n].it_sprite = (short)(next(3) ? 0 : 20000 + next(100));
        tiles[n].idle_ani = next(9);
        tiles[n].back = next(100); /* what an earlier tick left: the next one starts from nothing */
        tiles[n].obj1 = next(100);
        tiles[n].obj2 = next(100);
        tiles[n].ovl_xoff = next(9) - 4;
        tiles[n].ovl_yoff = next(9) - 4;
    }
    Digest d;
    for (int t = 0; t < ticks; t++) {
        client().world.ctick = t % 20;
        tick_all();
        for (int n = 0; n < TILEX * TILEY; n++) {
            const cmap &c = tiles[n];
            d.add(c.back);
            d.add(c.obj1);
            d.add(c.obj2);
            d.add(c.obj_xoff);
            d.add(c.obj_yoff);
            d.add(c.ovl_xoff);
            d.add(c.ovl_yoff);
            d.add(c.idle_ani);
            d.add(c.it_status);
            d.add(c.ch_status);
        }
    }
    d.add(client().world.ticker);
    return d.h;
}

} // namespace

TEST_CASE("tile animation: forty ticks over every status, speed and sprite")
{
    CHECK(run(0, 40) == 16725229939882592834ull);
    CHECK(run(1, 40) == 15459241685320564435ull);
}
