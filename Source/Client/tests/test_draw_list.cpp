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
 * The world view's draw list (game/draw_list.cpp): what gather_world() puts
 * in the list for a map holding one busy tile, that the list's submit calls
 * the renderer in the list's order, and that the minimap colours are applied
 * after the sprites are loaded.
 */
#include "doctest.h"
#include "interface_doubles.h"

#include "game/draw_list.h"
#include "game/sway.h"
#include "game/world_copy.h"

namespace {

struct Call {
    char what; /* s sprite, h shadow, a alpha, t text, c avgcol, w weather */
    int a, b, c, d, e, f;
    std::string text;
};

struct CallRenderer : NullRenderer {
    std::vector<Call> calls;
    std::vector<float> zooms; /* world_zoom calls */
    void world_zoom(float zoom, int, int) override
    {
        zooms.push_back(zoom);
    }
    void copysprite(int nr, int effect, int x, int y, int xoff, int yoff) override
    {
        calls.push_back({'s', nr, effect, x, y, xoff, yoff, ""});
    }
    void shadow(int nr, int x, int y, int xoff, int yoff) override
    {
        calls.push_back({'h', nr, x, y, xoff, yoff, 0, ""});
    }
    void alphaeffect_magic(int nr, int str, int x, int y, int xoff, int yoff) override
    {
        calls.push_back({'a', nr, str, x, y, xoff, yoff, ""});
    }
    void gputtext(int x, int y, int font, const char *text, int xoff, int yoff) override
    {
        calls.push_back({'t', x, y, font, xoff, yoff, 0, text});
    }
    void weather(Weather what, const WeatherGrid &grid, int xoff, int yoff) override
    {
        calls.push_back({'w', (int)what, xoff, yoff, grid.amount[0], grid.light[0], grid.sheltered[0], ""});
    }
    color_t get_avgcol(int nr) override
    {
        calls.push_back({'c', nr, 0, 0, 0, 0, 0, ""});
        return 1000 + nr;
    }
};

cmap *fresh_map(void)
{
    static cmap tiles[TILEX * TILEY];

    client().world = WorldCopy{};
    client().world.map = tiles;
    client().settings = Settings{};
    client().screen = ScreenState{};
    client().input = InputState{};
    client().input.selected_char = 12345;
    memset(tiles, 0, sizeof(tiles));
    for (int n = 0; n < TILEX * TILEY; n++) {
        tiles[n].x = (unsigned short)(100 + n % MAPX);
        tiles[n].y = (unsigned short)(200 + n / MAPX);
    }
    return tiles;
}

bool is(const DrawItem &it, Weather what)
{
    return it.kind == DrawItem::Weather && it.nr == (int)what;
}

int count(const DrawList &l, Weather what)
{
    int n = 0;

    for (const DrawItem &it : l.items) {
        n += is(it, what);
    }
    return n;
}

int count(const DrawList &l, DrawItem::Kind k)
{
    int n = 0;

    for (const DrawItem &it : l.items) {
        n += it.kind == k;
    }
    return n;
}

} // namespace

TEST_CASE("draw list: no map yet is the empty grid, top row first")
{
    DrawList l;

    fresh_map();
    gather_world(l, 0);
    REQUIRE(l.items.size() == (size_t)TILEX * TILEY);
    CHECK(l.items[0].kind == DrawItem::Sprite);
    CHECK(l.items[0].nr == SPR_EMPTY);
    CHECK(l.items[0].x == 0);
    CHECK(l.items[0].y == (TILEY - 1) * 32);
    CHECK(l.items[0].xoff == -176);
    CHECK(l.items[1].x == 32);
    CHECK(l.colours.empty());
    CHECK(!l.selected_visible);
}

TEST_CASE("draw list: an empty map is every tile's floor, then its object and character sprites (0 included, as the "
          "original drew them)")
{
    DrawList l;

    fresh_map();
    client().settings.do_shadow = 0;
    gather_world(l, 1);
    CHECK(l.items.size() == (size_t)TILEX * TILEY * 3 + 1); /* and the mask over the margin */
    CHECK(l.items.back().kind == DrawItem::Mask);
    CHECK(count(l, DrawItem::Shadow) == 0);
    CHECK(l.items[(size_t)TILEX * TILEY].y == (TILEY - 1) * 32); /* the object pass starts at the top row too */
}

TEST_CASE("draw list: one busy tile gives its items in the original's order")
{
    DrawList l;
    cmap *t = fresh_map();
    const int x = 5, y = 7, m = x + y * MAPX;

    client().settings.do_shadow = 1;
    client().screen.xoff = 10;
    client().screen.yoff = 20;
    t[m].back = 100;
    t[m].light = 3;
    t[m].obj1 = 200;
    t[m].obj2 = 300;
    t[m].obj_xoff = 4;
    t[m].obj_yoff = 6;
    t[m].ch_nr = 12345;
    t[m].emagic = 5;
    gather_world(l, 1);

    std::vector<DrawItem> mine;
    for (const DrawItem &it : l.items) {
        if (it.x == x * 32 && it.y == y * 32) {
            mine.push_back(it);
        }
    }
    /* floor, object, shadow, character, magic */
    REQUIRE(mine.size() == 5);
    CHECK(mine[0].kind == DrawItem::Sprite);
    CHECK(mine[0].nr == 100);
    CHECK(mine[0].effect == 3);
    CHECK(mine[0].xoff == 10);
    CHECK(mine[1].nr == 200);
    CHECK(mine[2].kind == DrawItem::Shadow);
    CHECK(mine[2].nr == 300);
    CHECK(mine[2].xoff == 14);
    CHECK(mine[2].yoff == 30); /* the shadow sits 4 lower */
    CHECK(mine[3].kind == DrawItem::Sprite);
    CHECK(mine[3].nr == 300);
    CHECK((mine[3].effect & 32) == 32); /* the selected character */
    CHECK(mine[3].yoff == 26);
    CHECK(mine[4].kind == DrawItem::Alpha);
    CHECK(mine[4].nr == 1);
    CHECK(mine[4].effect == 5);
    CHECK(l.selected_visible);

    /* the minimap colours: the floor where nothing is yet, then the object */
    int floors = 0, objects = 0;
    for (const MapColour &c : l.colours) {
        floors += c.only_if_unset;
        objects += !c.only_if_unset;
    }
    CHECK(floors == TILEX * TILEY);
    CHECK(objects == 1);
}

namespace {

/* what gather_world draws at a tile, "sprite:effect" each, without the empty sprites */
std::string at_tile(int x, int y)
{
    DrawList l;
    std::string all;

    gather_world(l, 1);
    for (const DrawItem &it : l.items) {
        if (it.kind == DrawItem::Sprite && it.nr && it.x == x * 32 && it.y == y * 32) {
            all += (all.empty() ? "" : " ") + std::to_string(it.nr) +
                   (it.effect ? ":" + std::to_string(it.effect) : "");
        }
    }
    return all;
}

} // namespace

TEST_CASE("draw list: what the player is about to do is marked where he does it")
{
    cmap *t = fresh_map();
    const int x = 5, y = 7;
    cmap &here = t[x + y * MAPX];
    cplayer &pl = client().world.pl;

    here.ch_nr = 77;
    here.ch_id = 9;
    CHECK(at_tile(x, y) == "");
    pl.goto_x = here.x, pl.goto_y = here.y;
    CHECK(at_tile(x, y) == "31");
    pl.goto_x = pl.goto_y = 0;
    pl.attack_cn = 77;
    CHECK(at_tile(x, y) == "34");
    pl.attack_cn = 0;
    pl.misc_action = DR_GIVE, pl.misc_target1 = 9;
    CHECK(at_tile(x, y) == "45");
    pl.misc_target1 = here.x, pl.misc_target2 = here.y;
    pl.misc_action = DR_DROP;
    CHECK(at_tile(x, y) == "32");
    pl.misc_action = DR_PICKUP;
    CHECK(at_tile(x, y) == "33");
    pl.misc_action = DR_USE;
    CHECK(at_tile(x, y) == "45");
    CHECK(at_tile(x + 1, y) == "");
}

TEST_CASE("draw list: wounds, death and a tomb lie over the character, a death without one on the tile")
{
    cmap *t = fresh_map();
    const int x = 5, y = 7;
    cmap &here = t[x + y * MAPX];

    here.injured = 2;
    CHECK(at_tile(x, y) == "1080");
    here.injured = 0;
    here.death = 3;
    CHECK(at_tile(x, y) == "282");
    here.obj2 = 300;
    CHECK(at_tile(x, y) == "300 282");
    here.death = 0;
    here.tomb = 1;
    here.light = 4;
    CHECK(at_tile(x, y) == "300:4 240:4");
}

TEST_CASE("draw list: a god who builds sees what each tile is")
{
    cmap *t = fresh_map();

    t[5 + 7 * MAPX].build_flags = MF_MOVEBLOCK | MF_TAVERN;
    CHECK(at_tile(5, 7) == "55 61");
    t[5 + 7 * MAPX].build_flags = 0x80000000u;
    CHECK(at_tile(5, 7) == "72");
}

TEST_CASE("draw list: the tile's floor, thing or character under the mouse is lit, and what is seen in the dark tinted")
{
    cmap *t = fresh_map();
    const int x = 5, y = 7;
    cmap &here = t[x + y * MAPX];
    ScreenState &screen = client().screen;

    here.back = 100, here.obj1 = 200, here.obj2 = 300;
    client().input.hightlight = HL_MAP;
    screen.tile_x = x, screen.tile_y = y;
    screen.tile_type = 0;
    CHECK(at_tile(x, y) == "100:16 200 300");
    screen.tile_type = 1;
    CHECK(at_tile(x, y) == "100 200:16 300");
    screen.tile_type = 2;
    CHECK(at_tile(x, y) == "100 200 300:16");
    screen.tile_type = 0;
    client().input.hightlight = 0;

    here.flags = INFRARED;
    CHECK(at_tile(x, y) == "100:256 200:256 300:256");
    here.flags = UWATER;
    CHECK(at_tile(x, y) == "100:512 200:512 300:512");
    here.flags = STONED;
    CHECK(at_tile(x, y) == "100 200 300:128");
    here.flags = INVIS;
    CHECK(at_tile(x, y) == "100 200 300:64");
}

TEST_CASE("draw list: Hide takes the walls that stand before the player, lowers the rock of a mine and keeps items")
{
    cmap *t = fresh_map();
    const int mx = TILEX / 2, my = TILEY / 2;
    auto put = [&](int x, int y, int sprite, unsigned flags = 0) {
        t[x + y * MAPX].obj1 = (unsigned short)sprite;
        t[x + y * MAPX].flags = flags;
    };

    put(mx + 3, my, 200);
    put(mx - 3, my + 3, 200);       /* behind him */
    put(mx + 4, my, 200, ISITEM);   /* a thing */
    put(mx + 5, my, 16340, ISITEM); /* rock to dig */
    put(mx + 6, my, 16357, ISITEM); /* low already */
    put(mx + 7, my, 16400, ISITEM); /* another kind of rock */
    put(mx + 8, my, 16422, ISITEM); /* no rock */
    put(mx + 1, my, 16340, ISITEM); /* the rock he faces */
    put(mx, my + 1, 16340, ISITEM); /* and the ones beside him */
    client().world.pl.dir = 1;
    CHECK(at_tile(mx + 3, my) == "200");
    CHECK(at_tile(mx + 5, my) == "16340");

    client().settings.pdata.hide = 1;
    CHECK(at_tile(mx + 3, my) == "201"); /* the picture after it is the low one */
    CHECK(at_tile(mx - 3, my + 3) == "200");
    CHECK(at_tile(mx + 4, my) == "200");
    CHECK(at_tile(mx + 5, my) == "457");
    CHECK(at_tile(mx + 6, my) == "16357");
    CHECK(at_tile(mx + 7, my) == "468");
    CHECK(at_tile(mx + 8, my) == "16422");
    CHECK(at_tile(mx + 1, my) == "16340");
    CHECK(at_tile(mx, my + 1) == "457");
    client().world.pl.dir = 4;
    CHECK(at_tile(mx, my + 1) == "16340");
    CHECK(at_tile(mx + 1, my) == "457");
    put(mx - 1, my, 16340, ISITEM);
    put(mx, my - 1, 16340, ISITEM);
    client().world.pl.dir = 2;
    CHECK(at_tile(mx - 1, my) == "16340");
    client().world.pl.dir = 3;
    CHECK(at_tile(mx, my - 1) == "16340");
}

TEST_CASE("draw list: a few floor tiles twinkle for a moment, each in its own time")
{
    cmap *t = fresh_map();
    cmap &here = t[5 + 7 * MAPX];
    int seen = 0;

    here.back = 16980;
    for (int ticker = 0; ticker < 6660; ticker++) { /* once in the whole round */
        client().world.ticker = ticker;
        DrawList l;
        if (ticker % 10 != 5) {
            continue;
        }
        gather_world(l, 1);
        for (const DrawItem &it : l.items) {
            if (it.nr > 16980 && it.nr < 16985) {
                CHECK(it.nr == 16982);
                seen++;
            }
        }
    }
    CHECK(seen == 1);
}

TEST_CASE("draw list: a character's name and health stand over it, as the player has chosen")
{
    DrawList l;
    cmap *t = fresh_map();
    const int m = 3 + 3 * MAPX;
    auto &pd = client().settings.pdata;
    auto shown = [&] {
        std::string text = "(none)";

        gather_world(l, 1);
        for (const DrawItem &it : l.items) {
            if (it.kind == DrawItem::Name) {
                text = l.names[(size_t)it.nr];
                CHECK(it.x == 96);
                CHECK(it.y == 96);
            }
        }
        return text;
    };

    t[m].ch_nr = 7;
    t[m].ch_id = 9;
    t[m].ch_proz = 40;
    client().world.names.told(7, "Joe", 9);
    pd.show_names = 1;
    pd.show_proz = 1;
    CHECK(shown() == "Joe 40%");
    CHECK(count(l, DrawItem::Name) == 1);
    pd.show_names = 0;
    CHECK(shown() == "40%");
    pd.show_names = 1;
    pd.show_proz = 0;
    CHECK(shown() == "Joe");
    pd.show_names = 0;
    CHECK(shown() == "(none)");
}

TEST_CASE("draw list: a tile the server marks unseen is drawn like any other")
{
    DrawList l;
    cmap *t = fresh_map();

    t[0].flags = INVIS;
    t[0].obj1 = 55;
    t[1].obj1 = 56;
    gather_world(l, 1);
    CHECK(l.colours.size() == (size_t)TILEX * TILEY + 2); /* every floor, and an object each on tiles 0 and 1 */
}

TEST_CASE("draw list: clouds and rain are items of the list, the rings on the ground before the objects")
{
    DrawList l;
    cmap *t = fresh_map();

    client().settings.do_shadow = 0;
    client().screen.xoff = -176;
    client().screen.yoff = 5;
    gather_world(l, 1);
    CHECK(count(l, Weather::Clouds) == 0);
    CHECK(count(l, Weather::Rain) == 0);
    CHECK(count(l, Weather::RainRings) == 0);

    std::array<unsigned char, ZE_KINDS> storm = {};
    storm[ZE_RAIN] = 80;
    client().world.zones.set(4, storm);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].zone = 4;
    }
    t[5 + 5 * MAPX].obj1 = 22; /* an object, to see where the rings go */
    client().world.clouds.update(client().world.map, client().world.zones);
    client().world.rain.update(client().world.map, client().world.zones);
    gather_world(l, 1);
    REQUIRE(count(l, Weather::Clouds) == 1); /* rain brings heavy clouds with it */
    REQUIRE(count(l, Weather::Rain) == 1);
    REQUIRE(count(l, Weather::RainRings) == 1);
    size_t splash = 0, object = 0, clouds = 0, rain = 0, last_floor = 0;
    for (size_t k = 0; k < l.items.size(); k++) {
        splash = is(l.items[k], Weather::RainRings) ? k : splash;
        clouds = is(l.items[k], Weather::Clouds) ? k : clouds;
        rain = is(l.items[k], Weather::Rain) ? k : rain;
        if (l.items[k].kind == DrawItem::Sprite && l.items[k].nr == 22) {
            object = k;
        }
        if (l.items[k].kind == DrawItem::Sprite && l.items[k].nr == 500) {
            last_floor = k;
        }
    }
    CHECK(last_floor < splash); /* on the ground: after the floors... */
    CHECK(splash < object);     /* ...and under what stands on it */
    CHECK(object < clouds);
    CHECK(clouds < rain); /* the drops fall over everything */
    CHECK(l.items[rain].xoff == -176);
    CHECK(l.items[rain].yoff == 5);
}

TEST_CASE("draw list: wet ground has puddles before the rings, and a character in it a reflection")
{
    DrawList l;
    cmap *t = fresh_map();
    const int m = 6 + 6 * MAPX;

    client().settings.do_shadow = 0;
    std::array<unsigned char, ZE_KINDS> wet = {};
    wet[ZE_WET] = 70;
    client().world.zones.set(4, wet);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].zone = 4;
    }
    t[m].ch_nr = 9;
    t[m].obj2 = 3000;
    client().world.puddles.update(client().world.map, client().world.zones);
    gather_world(l, 1);
    CHECK(count(l, Weather::Puddles) == 1);
    CHECK(count(l, Weather::RainRings) == 0); /* wet but not raining */
    REQUIRE(count(l, DrawItem::Reflect) == 1);
    for (const DrawItem &it : l.items) {
        if (it.kind == DrawItem::Reflect) {
            CHECK(it.nr == 3000);
            CHECK(it.wet == 179); /* 70% of 255 */
            CHECK(it.ch == 9);    /* it moves with the character */
        }
    }

    t[m].flags |= ROOFED; /* under a roof there is no wet ground, so no reflection */
    client().world.puddles.update(client().world.map, client().world.zones);
    gather_world(l, 1);
    CHECK(count(l, DrawItem::Reflect) == 0);
}

TEST_CASE("draw list: submit calls the renderer in the list's order, colours go in afterwards")
{
    DrawList l;
    CallRenderer r;
    cmap *t = fresh_map();
    const int m = 2 + 2 * MAPX;

    client().settings.do_shadow = 0;
    t[m].back = 11;
    t[m].obj1 = 22;
    gather_world(l, 1);
    submit_draw_list(l, r);
    REQUIRE(r.calls.size() + 1 == l.items.size()); /* the mask is not one of the recorded calls */
    for (size_t i = 0; i < r.calls.size(); i++) {
        CHECK(r.calls[i].what == 's');
        CHECK(r.calls[i].a == l.items[i].nr);
        CHECK(r.calls[i].d == l.items[i].y);
    }

    r.calls.clear();
    apply_map_colours(l, r);
    CHECK(r.calls.size() == l.colours.size());
    /* the floor of that tile, then its object's colour wins (written last) */
    const int idx = t[m].y + t[m].x * 1024;
    CHECK(client().world.xmap[idx] == 1022);
}

TEST_CASE("draw list: a spell's picture, a reflection and a look go to the renderer with all they need")
{
    struct Told : NullRenderer {
        std::string all;
        void spell_visual(int kind, int age16, bool front, int x, int y, int xoff, int yoff, int body) override
        {
            say({kind, age16, front, x, y, xoff, yoff, body});
        }
        void reflect(int nr, int effect, int x, int y, int xoff, int yoff, int wet) override
        {
            say({nr, effect, x, y, xoff, yoff, wet});
        }
        void sprite_look(int alpha, unsigned int tint) override
        {
            say({alpha, (int)tint});
        }
        void copysprite(int nr, int, int, int, int, int) override
        {
            say({nr});
        }
        void wind(int direction, int strength) override
        {
            say({direction, strength});
        }
        void say(std::initializer_list<int> numbers)
        {
            for (int n : numbers) {
                all += std::to_string(n) + " ";
            }
            all += "| ";
        }
    } told;
    DrawList l;
    DrawItem it;

    fresh_map();
    it.x = 1, it.y = 2, it.xoff = 3, it.yoff = 4;
    it.kind = DrawItem::SpellFx, it.nr = 7, it.effect = 40, it.wet = 1, it.body = 300;
    l.items.push_back(it);
    it.kind = DrawItem::Reflect, it.nr = 300, it.effect = 5, it.wet = 200;
    l.items.push_back(it);
    it.kind = DrawItem::Sprite, it.nr = 400, it.alpha = 128, it.tint = 0x102030;
    l.items.push_back(it);
    client().world.wind.direction = 90;
    client().world.wind.strength = 60;
    it.kind = DrawItem::Weather, it.nr = (int)Weather::Rain; /* the wind carries it */
    l.items.push_back(it);
    it.nr = (int)Weather::Fog;
    l.items.push_back(it);
    submit_draw_list(l, told);
    CHECK(told.all == "7 40 1 1 2 3 4 300 | 300 5 1 2 3 4 200 | 128 1056816 | 400 | 0 0 | 90 60 | ");
}

TEST_CASE("draw list: a floor colour is kept when the cell already holds one")
{
    DrawList l;
    CallRenderer r;
    cmap *t = fresh_map();

    t[0].back = 11;
    client().world.xmap[t[0].y + t[0].x * 1024] = 77;
    gather_world(l, 1);
    apply_map_colours(l, r);
    CHECK(client().world.xmap[t[0].y + t[0].x * 1024] == 77);
    client().world.xmap[t[0].y + t[0].x * 1024] = XMAP_PLAYER; /* the player's marker is replaced */
    apply_map_colours(l, r);
    CHECK(client().world.xmap[t[0].y + t[0].x * 1024] == 1011);
}

TEST_CASE("draw list: fog is the last item, only when some tile has fog, with the world's offset")
{
    DrawList l;
    CallRenderer r;
    cmap *t = fresh_map();

    client().settings.do_shadow = 0;
    client().screen.xoff = -176;
    client().screen.yoff = 5;
    gather_world(l, 1);
    CHECK(count(l, Weather::Fog) == 0); /* no fog, nothing to draw */
    gather_world(l, 0);
    CHECK(count(l, Weather::Fog) == 0);

    std::array<unsigned char, ZE_KINDS> mist = {};
    mist[ZE_FOG] = 100;
    client().world.zones.set(4, mist);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].zone = 4;
    }
    client().world.fog.update(client().world.map, client().world.zones);
    gather_world(l, 1);
    REQUIRE(count(l, Weather::Fog) == 1);
    REQUIRE(l.items.back().kind == DrawItem::Mask); /* only the mask is after it */
    const DrawItem &fog_item = l.items[l.items.size() - 2];
    REQUIRE(is(fog_item, Weather::Fog)); /* over everything the world drew */
    CHECK(fog_item.xoff == -176);
    CHECK(fog_item.yoff == 5);
    CHECK(fog_item.ch == 0); /* it moves with the camera only */

    gather_world(l, 0); /* no map yet: no fog either */
    CHECK(count(l, Weather::Fog) == 0);
    gather_world(l, 1);
    submit_draw_list(l, r);
    REQUIRE(r.calls.size() + 1 == l.items.size()); /* the mask makes no recorded call */
    CHECK(r.calls.back().what == 'w');
    CHECK(r.calls.back().a == (int)Weather::Fog);
    CHECK(r.calls.back().b == -176);
    CHECK(r.calls.back().c == 5);
    CHECK(r.calls.back().d == 255); /* the first tile: full fog, its own light, no shelter */
    CHECK(r.calls.back().e == t[0].light);
    CHECK(r.calls.back().f == 0);
}

TEST_CASE("draw list: a floor's light at its four corners is the weighted average of the seen tiles around them")
{
    DrawList l;
    cmap *t = fresh_map();
    const int x = 5, y = 7;

    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 2000; /* seen */
        t[n].light = 4;
    }
    t[x + y * MAPX].light = 12;                  /* the tile itself */
    t[x + 1 + y * MAPX].light = 8;               /* beside it, toward the right corners */
    t[x + (y + 1) * MAPX].ba_sprite = SPR_EMPTY; /* not seen: counts for nothing */
    gather_world(l, 1);

    const DrawItem *f = nullptr;

    for (const DrawItem &it : l.items) {
        if (it.kind == DrawItem::Sprite && it.x == x * 32 && it.y == y * 32 && it.lit) {
            f = &it;
            break;
        }
    }
    REQUIRE(f != nullptr);
    /* the 4 x 4 tiles around each corner, the middle ones weighing 2 x 2, the sides 2 and the rim 1: a few tiles of
       other light move the average a little (5.18, 5.25, 5.41, 5.5 of the base 4, the 12 and the 8) */
    CHECK(f->corner[0] == 5);
    CHECK(f->corner[1] == 5);
    CHECK(f->corner[2] == 5);
    CHECK(f->corner[3] == 6);
}

TEST_CASE("draw list: the world is zoomed while it is drawn, and only then")
{
    DrawList l;
    CallRenderer r;

    fresh_map();
    client().layout.world_zoom = 2.0f;
    submit_draw_list(l, r);
    client().layout.world_zoom = 1.0f;
    REQUIRE(r.zooms.size() == 2);
    CHECK(r.zooms[0] == 2.0f);
    CHECK(r.zooms[1] == 1.0f);
}

TEST_CASE("draw list: diamond dust is drawn over a zone with dust, only outdoors unless the zone allows it")
{
    DrawList l, none;
    cmap *t = fresh_map();
    std::array<unsigned char, ZE_KINDS> dust = {};

    dust[ZE_DUST] = 70;
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].zone = 5;
        t[n].flags |= ROOFED;
    }
    client().world.zones.set(5, dust);
    client().world.dust.update(client().world.map, client().world.zones);
    gather_world(none, 1);
    CHECK(count(none, Weather::Glints) == 0);

    client().world.zones.set(5, dust, true);
    client().world.dust.update(client().world.map, client().world.zones);
    gather_world(l, 1);
    CHECK(count(l, Weather::Glints) == 1);
}

TEST_CASE("draw list: rising ash is drawn last over a zone with ash, indoors only where the zone allows it")
{
    DrawList l, none;
    cmap *t = fresh_map();
    std::array<unsigned char, ZE_KINDS> ash = {};

    ash[ZE_ASH] = 70;
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].zone = 5;
        t[n].flags |= ROOFED;
    }
    client().world.zones.set(5, ash); /* a zone that keeps its weather outdoors: nothing falls inside */
    client().world.ash.update(client().world.map, client().world.zones);
    gather_world(none, 1);
    CHECK(count(none, Weather::Embers) == 0);

    client().world.zones.set(5, ash, true);
    client().world.ash.update(client().world.map, client().world.zones);
    gather_world(l, 1);
    CHECK(count(l, Weather::Embers) == 1);
}

TEST_CASE("draw list: snow lies on the ground, whitens what stands in it outdoors, and spares roofs and warm things")
{
    DrawList l, plain;
    cmap *t = fresh_map();
    const int open_at = 6 + 6 * MAPX, roofed_at = 7 + 6 * MAPX, warm_at = 8 + 6 * MAPX;

    client().settings.do_shadow = 0;
    std::array<unsigned char, ZE_KINDS> snow = {};
    snow[ZE_SNOW] = 60;
    snow[ZE_SNOWCOVER] = 100;
    client().world.zones.set(5, snow);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].zone = 5;
        t[n].x = (unsigned short)(100 + n % MAPX); /* each tile its own place: the snow depths are kept by it */
        t[n].y = (unsigned short)(100 + n / MAPX);
    }
    for (int m : {open_at, roofed_at, warm_at}) {
        t[m].obj1 = 20000;
    }
    t[roofed_at].flags |= ROOFED;
    t[warm_at].flags |= WARM;
    client().world.snow.update(client().world.map, client().world.zones);
    client().world.snowcover.update(client().world.map, client().world.zones);
    client().world.snow_depth.update(client().world.map, client().world.snowcover);
    gather_world(l, 1);

    CHECK(count(l, Weather::SnowGround) == 1);
    CHECK(count(l, Weather::Snow) == 1);
    /* the ground's snow is under the objects, the flakes over them and under the mask */
    size_t ground = 0, flakes = 0, mask = 0, first_object = l.items.size();
    for (size_t k = 0; k < l.items.size(); k++) {
        const DrawItem &it = l.items[k];

        ground = is(it, Weather::SnowGround) ? k : ground;
        flakes = is(it, Weather::Snow) ? k : flakes;
        mask = it.kind == DrawItem::Mask ? k : mask;
        if (it.kind == DrawItem::Sprite && it.nr == 20000 && first_object == l.items.size()) {
            first_object = k;
        }
    }
    CHECK(ground < first_object);
    CHECK(flakes > first_object);
    CHECK(flakes < mask);

    int snowy = 0, bare = 0;
    for (const DrawItem &it : l.items) {
        if (it.kind != DrawItem::Sprite || it.nr != 20000) {
            continue;
        }
        const bool white = (it.effect & (1 << 10)) != 0;

        if (white) {
            CHECK(((it.effect >> 20) & 255) > 200); /* deep: the zone has 100%, only its tent thins it */
        }
        snowy += white;
        bare += !white;
    }
    CHECK(snowy == 1); /* the open tile only: not the one under a roof, not the one with a fire */
    CHECK(bare == 2);

    /* with no snow over the zone there is nothing to draw and the sprites carry no snow */
    snow[ZE_SNOW] = snow[ZE_SNOWCOVER] = 0;
    client().world.zones.set(5, snow);
    client().world.snow.update(client().world.map, client().world.zones);
    client().world.snowcover.update(client().world.map, client().world.zones);
    client().world.snow_depth.update(client().world.map, client().world.snowcover);
    gather_world(plain, 1);
    for (const DrawItem &it : plain.items) {
        CHECK((it.effect & (1 << 10)) == 0);
    }

    /* a renderer that cannot clip the world (no margin) is not given snow either: its sprites are cached by effect */
    snow[ZE_SNOW] = snow[ZE_SNOWCOVER] = 100;
    client().world.zones.set(5, snow);
    client().world.snow.update(client().world.map, client().world.zones);
    client().world.snowcover.update(client().world.map, client().world.zones);
    client().world.snow_depth.update(client().world.map, client().world.snowcover);
    gather_world(plain, 1, false);
    for (const DrawItem &it : plain.items) {
        CHECK((it.effect & (1 << 10)) == 0);
    }
}

TEST_CASE("draw list: the margin around the window is drawn and masked, or left out where nothing can mask it")
{
    DrawList l, bare;

    fresh_map();
    client().settings.do_shadow = 0;
    gather_world(l, 1, true);
    gather_world(bare, 1, false);
    CHECK(l.items.back().kind == DrawItem::Mask);
    CHECK(count(l, DrawItem::Mask) == 1);
    CHECK(count(bare, DrawItem::Mask) == 0);
    /* the window's tiles only: floor, object and character of each */
    CHECK(bare.items.size() == (size_t)VIEWX * VIEWY * 3);
}

TEST_CASE("draw list: the mask stays put while the player steps within his tile and the world's offset follows")
{
    DrawList a, b;
    cmap *t = fresh_map();
    const int mid = (TILEX / 2) + (TILEY / 2) * MAPX;

    client().screen.xoff = -176;
    client().screen.yoff = 0;
    gather_world(a, 1, true);
    t[mid].obj_xoff = 6; /* a step later: the world is drawn 6 pixels back, the window is not */
    t[mid].obj_yoff = -3;
    client().screen.xoff = -176 - 6;
    client().screen.yoff = 3;
    gather_world(b, 1, true);
    REQUIRE(a.items.back().kind == DrawItem::Mask);
    REQUIRE(b.items.back().kind == DrawItem::Mask);
    CHECK(a.items.back().xoff == b.items.back().xoff);
    CHECK(a.items.back().yoff == b.items.back().yoff);
}

TEST_CASE("snow depth: the snow on a tile follows the zone's, melts under a warm thing and comes back slowly")
{
    cmap *t = fresh_map();
    const int m = 6 + 6 * MAPX;
    std::array<unsigned char, ZE_KINDS> snow = {};

    snow[ZE_SNOW] = 60;
    snow[ZE_SNOWCOVER] = 100;
    client().world.zones.set(6, snow);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].zone = 6;
        t[n].x = (unsigned short)(200 + n % MAPX);
        t[n].y = (unsigned short)(200 + n / MAPX);
    }
    auto tick = [&](int times) {
        for (int k = 0; k < times; k++) {
            client().world.snowcover.update(client().world.map, client().world.zones);
            client().world.snow_depth.update(client().world.map, client().world.snowcover);
        }
    };

    tick(1); /* first seen: as deep as the zone's snow */
    const int full = client().world.snow_depth.at(m);
    CHECK(full > 200);

    t[m].flags |= WARM; /* a light is lit: the snow melts away in about six seconds */
    tick(20);
    CHECK(client().world.snow_depth.at(m) < full - 30); /* going */
    tick(120);
    CHECK(client().world.snow_depth.at(m) == 0);
    CHECK(client().world.snow_depth.at(m + 1) == full); /* the tile beside it is as deep as before */

    t[m].flags &= ~WARM; /* the light goes out: the snow comes back a little at a time, not at once */
    tick(18 * 10);
    const int after_ten_seconds = client().world.snow_depth.at(m);
    CHECK(after_ten_seconds > 0);
    CHECK(after_ten_seconds < full / 4);
    tick(18 * 60 * 25);
    CHECK(client().world.snow_depth.at(m) == full);

    snow[ZE_SNOWCOVER] = 20; /* the zone's snow melts: the tile follows it down at once */
    client().world.zones.set(6, snow);
    tick(1);
    CHECK(client().world.snow_depth.at(m) < full / 3);

    t[m].flags |= ROOFED; /* under a roof there is none */
    tick(1);
    CHECK(client().world.snow_depth.at(m) == 0);
}

TEST_CASE("draw list: trees, bushes and flowers carry how they sway, walls and a renderer without margin do not")
{
    DrawList l, plain;
    cmap *t = fresh_map();
    const int tree_at = 6 + 6 * MAPX, bush_at = 7 + 6 * MAPX, flower_at = 8 + 6 * MAPX, wall_at = 9 + 6 * MAPX;

    client().settings.do_shadow = 0;
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].x = (unsigned short)(100 + n % MAPX);
        t[n].y = (unsigned short)(100 + n / MAPX);
    }
    t[tree_at].obj1 = 1238;
    t[bush_at].obj1 = 1112;
    t[flower_at].obj1 = 336;
    t[wall_at].obj1 = 20000;
    gather_world(l, 1);

    auto group_of = [&](const DrawList &list, int sprite) {
        for (const DrawItem &it : list.items) {
            if (it.kind == DrawItem::Sprite && it.nr == sprite) {
                return (unsigned)it.effect >> SWAY_SHIFT & 3u;
            }
        }
        return 99u;
    };
    CHECK(group_of(l, 1238) == SWAY_TREE);
    CHECK(group_of(l, 1112) == SWAY_TREE); /* a round tree with a trunk, once taken for a bush */
    CHECK(group_of(l, 336) == SWAY_PLANT);
    CHECK(group_of(l, 20000) == 0);

    gather_world(plain, 1, false);
    CHECK(group_of(plain, 1238) == 0);
}

namespace {
struct SpellRenderer : CallRenderer {
    bool spell_visuals(void) const override
    {
        return true;
    }
    void spell_visual(int kind, int age16, bool front, int, int, int, int, int) override
    {
        calls.push_back({'v', kind, age16, front, 0, 0, 0, ""});
    }
};
} // namespace

TEST_CASE("draw list: a spell picture is drawn behind and in front of its character and replaces the plain glows")
{
    SpellRenderer r;
    Renderer *saved = app().renderer;
    cmap *t = fresh_map();
    const int m = 5 + 7 * MAPX;

    app().renderer = &r;
    client().settings.do_shadow = 0;
    t[m].obj2 = 300;
    t[m].ch_nr = 77;
    t[m].gmagic = 4;
    t[m].cmagic = 2;
    t[m].spell = 1;
    client().world.ticker = 100;
    client().world.spell_fx.start(77, 1, 98);
    client().screen.interp_f = 0.5f;

    DrawList l;
    gather_world(l, 1);
    std::vector<DrawItem> mine;
    for (const DrawItem &it : l.items) {
        if (it.x == 5 * 32 && it.y == 7 * 32) {
            mine.push_back(it);
        }
    }
    app().renderer = saved;
    /* the picture twice (behind, in front of the character's sprite) and no plain glow: not the green one, nor
       the blue one a self-cast puts on the same tile */
    std::vector<DrawItem> pics, others;
    for (const DrawItem &it : mine) {
        (it.kind == DrawItem::SpellFx ? pics : others).push_back(it);
    }
    REQUIRE(pics.size() == 2);
    CHECK(pics[0].wet == 0);
    CHECK(pics[0].nr == 1);
    CHECK(pics[0].effect == 40); /* 2.5 ticks old */
    CHECK(pics[1].wet == 1);
    size_t back = 0, front = 0, sprite = 0, n = 0;
    int glows = 0;
    for (const DrawItem &it : mine) {
        back = it.kind == DrawItem::SpellFx && it.wet == 0 ? n : back;
        front = it.kind == DrawItem::SpellFx && it.wet == 1 ? n : front;
        sprite = it.kind == DrawItem::Sprite && it.nr == 300 ? n : sprite;
        glows += it.kind == DrawItem::Alpha;
        n++;
    }
    CHECK(back < sprite);
    CHECK(sprite < front);
    CHECK(glows == 0);
}

TEST_CASE("draw list: a renderer with spell pictures draws no plain glow, picture or not")
{
    SpellRenderer r;
    Renderer *saved = app().renderer;
    cmap *t = fresh_map();
    const int m = 5 + 7 * MAPX;

    app().renderer = &r;
    t[m].emagic = 3;
    t[m].gmagic = 3;
    t[m].cmagic = 3;

    DrawList l;
    gather_world(l, 1);
    app().renderer = saved;
    CHECK(count(l, DrawItem::Alpha) == 0);
}

TEST_CASE("draw list: a renderer without spell pictures keeps the plain glow")
{
    DrawList l;
    cmap *t = fresh_map();
    const int m = 5 + 7 * MAPX;

    t[m].ch_nr = 77;
    t[m].gmagic = 4;
    t[m].spell = 1;
    client().world.spell_fx.start(77, 1, 0);
    gather_world(l, 1);
    CHECK(count(l, DrawItem::SpellFx) == 0);
    int glow = 0;
    for (const DrawItem &it : l.items) {
        glow += it.kind == DrawItem::Alpha && it.nr == 2;
    }
    CHECK(glow == 1);
}

TEST_CASE("spell fx: a cast starts, restarts and runs out after two seconds")
{
    SpellFx fx;

    CHECK(fx.kind_of(5) == -1);
    fx.start(5, 1, 10);
    fx.start(6, 1, 20);
    CHECK(fx.kind_of(5) == 1);
    CHECK(fx.age16(5, 14, 0.5f) == 72);
    fx.start(5, 1, 30); /* again: the picture starts over */
    CHECK(fx.list.size() == 2);
    CHECK(fx.age16(5, 30, 0.0f) == 0);
    fx.expire(10 + SpellFx::LIFETIME - 1);
    CHECK(fx.list.size() == 2);
    fx.expire(20 + SpellFx::LIFETIME);
    REQUIRE(fx.list.size() == 1);
    CHECK(fx.kind_of(5) == 1);
    CHECK(fx.kind_of(6) == -1);
}
