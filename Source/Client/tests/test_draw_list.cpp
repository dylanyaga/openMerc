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
#include "game/world_copy.h"

/* the look table lives in engine.cpp; the tests link stubs (lookup() is test_input.cpp's, always "") */
static std::vector<int> proz_set; /* nr, id, proz of each set_look_proz call */
void set_look_proz(unsigned short nr, unsigned short id, int proz)
{
    proz_set.insert(proz_set.end(), {nr, id, proz});
}

namespace {

struct Call {
    char what; /* s sprite, h shadow, a alpha, t text, c avgcol, f fog */
    int a, b, c, d, e, f;
    std::string text;
};

struct CallRenderer : NullRenderer {
    std::vector<Call> calls;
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
    void fog(const unsigned char *density, const unsigned char *light, int xoff, int yoff) override
    {
        calls.push_back({'f', xoff, yoff, density == client().world.fog.data(), density[0],
                         light == client().world.fog.light_data(), 0, ""});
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
    CHECK(l.items.size() == (size_t)TILEX * TILEY * 3);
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
    t[m].flags = EMAGIC1 | (1u << 24); /* magic of strength 5 */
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

TEST_CASE("draw list: a character's name is gathered with its hitpoint percentage set first")
{
    DrawList l;
    cmap *t = fresh_map();
    const int m = 3 + 3 * MAPX;

    client().settings.pdata.show_names = 1;
    t[m].ch_nr = 7;
    t[m].ch_id = 9;
    t[m].ch_proz = 40;
    proz_set.clear();
    gather_world(l, 1);
    REQUIRE(proz_set.size() == 3);
    CHECK(proz_set[0] == 7);
    CHECK(proz_set[1] == 9);
    CHECK(proz_set[2] == 40);
    REQUIRE(count(l, DrawItem::Name) == 1);
    for (const DrawItem &it : l.items) {
        if (it.kind == DrawItem::Name) {
            CHECK(l.names[(size_t)it.nr] == ""); /* the stub names nobody */
            CHECK(it.x == 96);
            CHECK(it.y == 96);
        }
    }
}

TEST_CASE("draw list: hidden tiles draw no floor colour, invisible ones no object")
{
    DrawList l;
    cmap *t = fresh_map();

    t[0].flags = INVIS;
    t[0].obj1 = 55;
    t[1].obj1 = 56;
    gather_world(l, 1);
    CHECK(l.colours.size() == (size_t)TILEX * TILEY); /* tile 0 has neither; tile 1's object is the extra */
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
    REQUIRE(r.calls.size() == l.items.size());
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
    CHECK(count(l, DrawItem::Fog) == 0); /* no fog, nothing to draw */
    gather_world(l, 0);
    CHECK(count(l, DrawItem::Fog) == 0);

    std::array<unsigned char, ZE_KINDS> mist = {};
    mist[ZE_FOG] = 100;
    client().world.zones.set(4, mist);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].zone = 4;
    }
    client().world.fog.update(client().world.map, client().world.zones);
    gather_world(l, 1);
    REQUIRE(count(l, DrawItem::Fog) == 1);
    REQUIRE(l.items.back().kind == DrawItem::Fog); /* over everything the world drew */
    CHECK(l.items.back().xoff == -176);
    CHECK(l.items.back().yoff == 5);
    CHECK(l.items.back().ch == 0); /* it moves with the camera only */

    gather_world(l, 0); /* no map yet: no fog either */
    CHECK(count(l, DrawItem::Fog) == 0);
    gather_world(l, 1);
    submit_draw_list(l, r);
    REQUIRE(r.calls.size() == l.items.size());
    CHECK(r.calls.back().what == 'f');
    CHECK(r.calls.back().a == -176);
    CHECK(r.calls.back().b == 5);
    CHECK(r.calls.back().c == 1); /* the world's own density array */
    CHECK(r.calls.back().d == 255);
    CHECK(r.calls.back().e == 1);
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

namespace {
struct ShadeRenderer : NullRenderer {
    std::vector<std::array<unsigned char, 4>> shades; /* per floor drawn with copysprite_lit, in order */
    int sprite_luma(int nr) override
    {
        return nr == 600 ? 40 : 120;
    }
    void copysprite_lit(int, int, int, int, int, int, const unsigned char[4], const unsigned char shade[4]) override
    {
        shades.push_back({shade[0], shade[1], shade[2], shade[3]});
    }
};
} // namespace

TEST_CASE("draw list: inside fog a floor's colour is drawn toward the tiles around it, outside fog it is left as it is")
{
    DrawList l;
    ShadeRenderer r;
    cmap *t = fresh_map();
    const int x = 10, y = 10;

    client().settings.do_shadow = 0;
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].back = 700; /* luma 120 */
    }
    t[x + y * MAPX].back = 600; /* luma 40, among brighter tiles */
    gather_world(l, 1);
    submit_draw_list(l, r);
    for (const auto &s : r.shades) {
        CHECK(s == std::array<unsigned char, 4>{128, 128, 128, 128}); /* no fog: as it is */
    }

    std::array<unsigned char, ZE_KINDS> mist = {};
    mist[ZE_FOG] = 100;
    client().world.zones.set(4, mist);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].zone = 4;
    }
    client().world.fog.update(client().world.map, client().world.zones);
    r.shades.clear();
    gather_world(l, 1);
    submit_draw_list(l, r);

    const DrawItem *dark = nullptr;
    size_t at = 0, k = 0;

    for (const DrawItem &it : l.items) {
        if (it.kind == DrawItem::Sprite && it.lit) {
            if (it.x == x * 32 && it.y == y * 32) {
                dark = &it;
                at = k;
            }
            k++;
        }
    }
    REQUIRE(dark != nullptr);
    REQUIRE(at < r.shades.size());
    /* the dark tile is brightened toward its surroundings at every corner: the corner's tiles average
       (40 + 3 * 120) / 4 = 100, 100 / 40 = 2.5 times, capped at 2x (255) */
    for (int c = 0; c < 4; c++) {
        CHECK(r.shades[at][(size_t)c] > 200);
    }
    /* a bright tile far away has all four corners among the same tiles: as it is */
    CHECK(r.shades[0] == std::array<unsigned char, 4>{128, 128, 128, 128});
}
