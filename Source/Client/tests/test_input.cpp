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
 * Client unit test for the mouse (input.cpp, linked as it is): what a click, a
 * right click and a plain move do at every pixel of the canvas, in the classic
 * and the modern layout, with the backpack, shop, skills and map filled in.
 * The result of each call (the highlight, the cursor, the walk, the selected
 * character and every packet sent) is folded into one digest per scene.
 */
#include "doctest.h"
#include "interface_doubles.h"

#include <cmath>
#include <cstdint>

#include "platform/keys.h"
#include "game/purse.h"
#include "app/settings.h"
#include "game/world_copy.h"

/* what input.cpp uses from engine.cpp, and what the rest of the client does for it */
const char *const at_name[5] = {"Braveness", "Willpower", "Intuition", "Agility", "Strength"};
static SkillRow test_skill = {7, 'C', "name", "desc", {0, 1, 2}};
const SkillRow &sorted_skill(int)
{
    return test_skill;
}
int attrib_needed(int n, int v)
{
    return 100 + n + v;
}
int hp_needed(int v)
{
    return 200 + v;
}
int end_needed(int v)
{
    return 300 + v;
}
int mana_needed(int v)
{
    return 400 + v;
}
int skill_needed(int n, int v)
{
    return 500 + n + v;
}
extern const char *const rank[24];
const char *const rank[24] = {};
int points2rank(int)
{
    return 0;
}
const char *lookup(int, unsigned short)
{
    return "";
}
static int exits;
void cmd_exit(void)
{
    exits++;
}

namespace {

struct Hash {
    uint64_t h = 1469598103934665603ull;
    void add(long long v)
    {
        for (int i = 0; i < 8; i++) {
            h = (h ^ (unsigned char)(v >> (8 * i))) * 1099511628211ull;
        }
    }
};

/* a world with something everywhere */
void fill_world(int held)
{
    static struct cmap tiles[TILEX * TILEY];
    uint32_t r = 12345;
    auto next = [&r](int n) {
        r = r * 1103515245u + 12345u;
        return (int)((r >> 16) % n);
    };
    for (int n = 0; n < TILEX * TILEY; n++) {
        memset(&tiles[n], 0, sizeof(tiles[n]));
        tiles[n].x = n % TILEX;
        tiles[n].y = n / TILEX;
        tiles[n].ba_sprite = 1000 + next(50);
        tiles[n].ch_nr = next(3) ? 0 : 1 + next(500);
        tiles[n].ch_sprite = tiles[n].ch_nr ? 100 : 0;
        tiles[n].it_sprite = next(3) ? 0 : 20000 + next(20);
        tiles[n].flags = next(4) ? 0 : (1u << next(8));
    }
    client().world.map = tiles;
    memset(&client().world.pl, 0, sizeof(client().world.pl));
    auto &pl = client().world.pl;
    for (int n = 0; n < 40; n++) {
        pl.item[n] = next(3) ? 0 : 100 + n;
        pl.item_p[n] = next(2) ? 0 : 1;
    }
    for (int n = 0; n < 20; n++) {
        pl.worn[n] = next(2) ? 0 : 200 + n;
    }
    for (int n = 0; n < MAXSKILL; n++) {
        pl.skill[n][ST_BARE] = next(2) ? 0 : 1 + next(60);
        pl.skill[n][ST_TOTAL] = 1;
    }
    for (int n = 0; n < 5; n++) {
        pl.attrib[n][ST_BARE] = 10 + n;
    }
    pl.hp[ST_BARE] = pl.end[ST_BARE] = pl.mana[ST_BARE] = 10;
    pl.gold = 123456;
    pl.citem = held;
    memset(&client().world.shop, 0, sizeof(client().world.shop));
    client().world.shop.nr = 3;
    for (int n = 0; n < MAXSHOP; n++) {
        client().world.shop.item[n] = next(2) ? 0 : 300 + n;
    }
    client().world.show_shop = 1;
    client().world.show_look = 0;
    client().world.ticker = 1000;
    client().input = InputState{};
    client().screen.skill_pos = 0;
    client().screen.inv_pos = 0;
    client().screen.noshop = 0;
    memset(client().screen.stat_raised, 0, sizeof(client().screen.stat_raised));
}

uint64_t sweep(int w, int h, int held, int step)
{
    WithRenderer rr;
    WithSocket net;
    WithSound sound;
    Hash d;
    client().purse.key(27); /* an earlier case may have left the purse's window open */
    client().autowalk.mouse(-1, -1, MS_MOVE);
    client().settings = Settings{};
    client().world = WorldCopy{};
    fill_world(held);
    client().screen = ScreenState{};
    exits = 0;
    app().init_done = 1;
    for (int state : {MS_MOVE, MS_LB_UP, MS_RB_UP}) {
        for (int y = 0; y < h; y += step) {
            for (int x = 0; x < w; x += step) {
                net.sent.clear();
                int shop = client().world.show_shop;
                mouse(x, y, state);
                InputState &in = client().input;
                d.add(in.hightlight);
                d.add(in.hightlight_sub);
                d.add(in.cursor_type);
                d.add(in.xmove);
                d.add(in.selected_char);
                d.add(client().world.show_shop);
                d.add(client().screen.noshop);
                d.add(client().screen.skill_pos);
                d.add(client().screen.inv_pos);
                d.add(client().screen.tile_type);
                d.add(client().world.pl.citem);
                d.add(net.sent.size());
                for (const auto &p : net.sent) {
                    for (unsigned char c : p) {
                        d.add(c);
                    }
                }
                if (shop && !client().world.show_shop) {
                    client().world.show_shop = 1; /* every pixel meets the same shop */
                    client().screen.noshop = 0;
                }
            }
        }
    }
    d.add(sound.played);
    d.add(exits);
    return d.h;
}

} // namespace

TEST_CASE("input: the mouse at every pixel")
{
    modern();
    CHECK(sweep(1920, 1080, 0, 1) == 13814255439610251229ull);
    modern();
    CHECK(sweep(1920, 1080, 77, 1) == 17982949403785288101ull);
}

TEST_CASE("input: a zoomed world is clicked where it is drawn")
{
    WithRenderer rr;
    WithSocket net;
    WithSound sound;
    int cx, cy, checked = 0;

    modern();
    client().settings = Settings{};
    client().world = WorldCopy{};
    fill_world(0);
    client().screen = ScreenState{};
    app().init_done = 1;
    ui_zoom_centre(&cx, &cy);
    for (float zoom : {2.0f, 0.5f, 3.0f}) {
        for (int dy = -200; dy <= 200; dy += 20) {
            for (int dx = -300; dx <= 300; dx += 20) {
                client().layout.world_zoom = 1.0f;
                client().screen.tile_x = client().screen.tile_y = -2; /* off the map leaves them alone */
                mouse(cx + dx, cy + dy, MS_MOVE);
                const int tile_x = client().screen.tile_x, tile_y = client().screen.tile_y;

                /* the same point of the world, drawn zoomed about the centre */
                client().layout.world_zoom = zoom;
                client().screen.tile_x = client().screen.tile_y = -2;
                const int zx = cx + (int)std::lround((float)dx * zoom), zy = cy + (int)std::lround((float)dy * zoom);

                mouse(zx, zy, MS_MOVE);
                /* exact for whole pixels both ways; a point a panel takes (the autowalk's, say) does not reach the world */
                INFO("zoom ", zoom, " dx ", dx, " dy ", dy, " first ", tile_x, ",", tile_y);
                if ((zoom != 1.0f) && tile_x != -2 && client().screen.tile_x != -2) {
                    CHECK(client().screen.tile_x == tile_x);
                    CHECK(client().screen.tile_y == tile_y);
                    checked++;
                }
            }
        }
    }
    client().layout.world_zoom = 1.0f;
    CHECK(checked > 400);
}

TEST_CASE("layout: the wheel's zoom steps are whole sizes and stop at both ends")
{
    CHECK(ui_next_zoom(1.0f, 1) == 2.0f);
    CHECK(ui_next_zoom(1.0f, -1) == 0.5f);
    CHECK(ui_next_zoom(3.0f, 1) == 3.0f);
    CHECK(ui_next_zoom(0.5f, -1) == 0.5f);
    CHECK(ui_next_zoom(1.8f, 1) == 3.0f); /* between steps: from the nearest */
    float z = 1.0f;
    for (int i = 0; i < 20; i++) {
        z = ui_next_zoom(z, 1);
    }
    CHECK(z == 3.0f);
    for (int i = 0; i < 20; i++) {
        z = ui_next_zoom(z, -1);
    }
    CHECK(z == 0.5f);
}

TEST_CASE("input: a click beside the map, not on a panel, starts no autowalk")
{
    WithRenderer rr;
    WithSocket net;
    WithSound sound;
    int outside = 0;

    modern();
    client().settings = Settings{};
    client().world = WorldCopy{};
    fill_world(0);
    client().screen = ScreenState{};
    app().init_done = 1;
    for (int y = 0; y < 1080; y++) {
        for (int x = 0; x < 1920; x++) {
            if (ui_over_panel(x, y)) { /* the autowalk compass is a panel */
                continue;
            }
            client().input.xmove = 0;
            mouse(x, y, MS_LB_UP);
            CHECK(client().input.xmove == 0);
            outside++;
        }
    }
    CHECK(outside > 100000);
}
