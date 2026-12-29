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
 * the renderer in the list's order, and what the minimap is told.
 */
#include "doctest.h"
#include "interface_doubles.h"

#include "game/draw_list.h"
#include "game/iso.h"
#include "Common/proto/gen/merc.pb.h"
#include "game/sway.h"
#include "known_sprites.h"
#include "game/world_copy.h"

namespace {

struct Call {
    char what; /* s sprite, h shadow, t text, m quest mark, c avgcol, w weather */
    int a, b;  /* its number, its effect */
    Foot foot;
    std::string text;            /* t */
    std::vector<int> first = {}; /* w: the first tile's amount, light and shelter */
};

struct CallRenderer : NullRenderer {
    std::vector<Call> calls;
    std::vector<WorldView> views; /* begin_world */
    int ended = 0;
    void begin_world(const WorldView &view) override
    {
        views.push_back(view);
    }
    void end_world(void) override
    {
        ended++;
    }
    void sprite(const WorldSprite &what, Foot foot) override
    {
        calls.push_back({'s', what.nr, (int)what.effect, foot, ""});
    }
    void shadow(const Caster &thing, Foot foot, int source) override
    {
        calls.push_back({'h', thing.nr, source, foot, ""});
    }
    void mark(char what, color_t colour, Foot foot) override
    {
        calls.push_back({'m', (int)colour, 0, foot, std::string(1, what)});
    }
    void name(const char *text, Foot foot) override
    {
        calls.push_back({'t', 0, 0, foot, text});
    }
    void weather(Weather what, const WeatherGrid &grid, Foot first) override
    {
        calls.push_back({'w', (int)what, 0, first, "", {grid.amount[0], grid.light[0], grid.sheltered[0]}});
    }
    color_t get_avgcol(int nr) override
    {
        calls.push_back({'c', nr, 0, {0, 0}, ""});
        return 1000 + nr;
    }
};

cmap *fresh_map(void)
{
    static cmap tiles[TILEX * TILEY];

    fresh_world();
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
    return it.kind == DrawItem::Weather && it.weather == what;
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

TEST_CASE("draw list: no map yet is the unseen floor everywhere, top row first")
{
    DrawList l;
    KnownSprites sprites;

    sprites.own().read();
    fresh_map();
    gather_world(l, 0);
    REQUIRE(l.items.size() == (size_t)TILEX * TILEY);
    CHECK(l.items[0].kind == DrawItem::Sprite);
    CHECK(l.items[0].nr == picture(Picture::unseen_ground));
    CHECK(l.items[0].x == 0);
    CHECK(l.items[0].y == TILEY - 1);
    CHECK(l.items[0].xoff == -176);
    CHECK(l.items[1].x == 1);
    CHECK(!l.selected_visible);
}

TEST_CASE("draw list: an empty map is every tile's floor, and nothing for the things that are not there")
{
    DrawList l;

    fresh_map();
    gather_world(l, 1);
    CHECK(l.items.size() == (size_t)TILEX * TILEY + 1); /* and the mask over the margin */
    CHECK(l.items.back().kind == DrawItem::Mask);
    CHECK(count(l, DrawItem::Floor) == TILEX * TILEY);
}

TEST_CASE("draw list: one busy tile gives its items in the original's order")
{
    DrawList l;
    cmap *t = fresh_map();
    const int x = 5, y = 7, m = x + y * MAPX;

    client().screen.xoff = 10;
    client().screen.yoff = 20;
    t[m].back = 100;
    t[m].light = 3;
    t[m].obj1 = 200;
    t[m].obj2 = 300;
    t[m].obj_xoff = 4;
    t[m].obj_yoff = 6;
    t[m].ch_nr = 12345;
    gather_world(l, 1);

    std::vector<DrawItem> mine;
    for (const DrawItem &it : l.items) {
        if (it.x == x && it.y == y) {
            mine.push_back(it);
        }
    }
    /* floor, object, character */
    REQUIRE(mine.size() == 3);
    CHECK(mine[0].kind == DrawItem::Floor);
    CHECK(mine[0].nr == 100);
    CHECK(mine[0].effect == (3 | (int)FX_LIGHTED));
    CHECK(mine[0].xoff == 10);
    CHECK(mine[1].nr == 200);
    CHECK(mine[1].casts == 200);
    CHECK(mine[2].kind == DrawItem::Sprite);
    CHECK(mine[2].nr == 300);
    CHECK((mine[2].effect & (int)FX_SELECTED) != 0);
    CHECK(mine[2].xoff == 14);
    CHECK(mine[2].yoff == 26);
    CHECK(mine[2].casts == 300);
    CHECK(l.selected_visible);
}

namespace {

/* what gather_world draws at a tile, "sprite:effect" each, without the empty sprites and the unseen floor; that all have
   the light of the world is not said */
std::string at_tile(int x, int y)
{
    DrawList l;
    std::string all;
    const int unseen = picture(Picture::unseen_ground);

    gather_world(l, 1);
    for (const DrawItem &it : l.items) {
        if ((it.kind == DrawItem::Sprite || it.kind == DrawItem::Floor) && it.nr && it.nr != unseen && it.x == x &&
            it.y == y) {
            const int effect = it.effect & ~(int)FX_LIGHTED;

            all += (all.empty() ? "" : " ") + std::to_string(it.nr) + (effect ? ":" + std::to_string(effect) : "");
        }
    }
    return all;
}

} // namespace

TEST_CASE("draw list: a tile the player does not see has the floor for that, the others their own")
{
    DrawList l;
    KnownSprites sprites;
    cmap *t = fresh_map();
    std::map<int, int> floors;

    sprites.own().read();
    REQUIRE(picture(Picture::unseen_ground) > 0);
    t[5 + 7 * MAPX].back = t[5 + 7 * MAPX].ba_sprite = 100;
    gather_world(l, 1);
    for (const DrawItem &it : l.items) {
        if (it.kind == DrawItem::Floor) {
            floors[it.nr]++;
        }
    }
    CHECK(floors == std::map<int, int>{{100, 1}, {picture(Picture::unseen_ground), TILEX * TILEY - 1}});

    /* one the client has no picture of is a floor too, not a thing that stands there */
    t[5 + 7 * MAPX].back = t[5 + 7 * MAPX].ba_sprite = app().sprites.end();
    CHECK(at_tile(5, 7) == std::to_string(picture(Picture::unknown_ground)));
}

TEST_CASE("draw list: what the player is about to do is marked where he does it")
{
    cmap *t = fresh_map();
    const int x = 5, y = 7;
    cmap &here = t[x + y * MAPX];
    cplayer &pl = client().world.pl;
    KnownSprites sprites;

    sprites.own().read();
    here.ch_nr = 77;
    here.ch_id = 9;
    CHECK(at_tile(x, y) == "");
    pl.goto_x = here.x, pl.goto_y = here.y;
    CHECK(at_tile(x, y) == std::to_string(picture(Picture::mark_goto)));
    pl.goto_x = pl.goto_y = 0;
    pl.attack_cn = 77;
    CHECK(at_tile(x, y) == std::to_string(picture(Picture::mark_attack)));
    pl.attack_cn = 0;
    pl.misc_action = DR_GIVE, pl.misc_target1 = 9;
    CHECK(at_tile(x, y) == std::to_string(picture(Picture::mark_use)));
    pl.misc_target1 = here.x, pl.misc_target2 = here.y;
    pl.misc_action = DR_DROP;
    CHECK(at_tile(x, y) == std::to_string(picture(Picture::mark_drop)));
    pl.misc_action = DR_PICKUP;
    CHECK(at_tile(x, y) == std::to_string(picture(Picture::mark_pick_up)));
    pl.misc_action = DR_USE;
    CHECK(at_tile(x, y) == std::to_string(picture(Picture::mark_use)));
    CHECK(at_tile(x + 1, y) == "");
}

TEST_CASE("draw list: who walks nowhere has no mark at the map's edge, where his last target's row begins")
{
    cmap *t = fresh_map();
    const int x = 5, y = 7;
    cmap &edge = t[x + y * MAPX];
    cplayer &pl = client().world.pl;
    KnownSprites sprites;

    sprites.own().read();
    edge.x = 0, edge.y = 44;
    pl.goto_x = 0, pl.goto_y = 44; /* what the server tells when a walk to 29, 44 is over */
    CHECK(at_tile(x, y) == "");
    edge.x = 1;
    pl.goto_x = 1;
    CHECK(at_tile(x, y) == std::to_string(picture(Picture::mark_goto)));
    pl.goto_x = pl.goto_y = 0;
}

TEST_CASE("draw list: wounds, death and a tomb lie over the character, a death without one on the tile")
{
    cmap *t = fresh_map();
    const int x = 5, y = 7;
    cmap &here = t[x + y * MAPX];

    KnownSprites sprites;

    sprites.own().read();
    here.injured = 2;
    CHECK(at_tile(x, y) == std::to_string(picture(Picture::blood, 1)));
    here.injured = 0;
    here.death = 3;
    CHECK(at_tile(x, y) == std::to_string(picture(Picture::death_mist, 2)));
    here.obj2 = 300;
    CHECK(at_tile(x, y) == "300 " + std::to_string(picture(Picture::death_mist, 2)));
    here.death = 0;
    here.tomb = 1;
    here.light = 4;
    CHECK(at_tile(x, y) == "300:4 " + std::to_string(picture(Picture::tomb_rising)) + ":4");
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

TEST_CASE("draw list: Hide lowers what stands before the player, but not the rock he faces and what he can look at")
{
    KnownSprites sprites;
    cmap *t = fresh_map();
    const int mx = TILEX / 2, my = TILEY / 2;
    auto put = [&](int x, int y, int sprite, unsigned flags = 0) {
        t[x + y * MAPX].obj1 = (unsigned short)sprite;
        t[x + y * MAPX].flags = flags;
    };

    sprites.add(200, "things/pillar").add(150, "things/pillar.low").add(210, "things/chest");
    sprites.add(300, "things/mine_walls/grey.1").add(301, "things/mine_walls/grey.2");
    sprites.add(302, "things/stone_piles/grey").add(151, "things/mine_walls/grey.low");
    sprites.say("things/mine_walls/grey", "low_as_item = \"yes\"").read();
    put(mx + 3, my, 200);
    put(mx - 3, my + 3, 200);     /* behind him */
    put(mx + 4, my, 210, ISITEM); /* a thing that has no low picture */
    put(mx + 5, my, 300, ISITEM); /* rock to dig */
    put(mx + 6, my, 151, ISITEM); /* low already */
    put(mx + 7, my, 301, ISITEM); /* rock that is dug at: the number after it is another thing's */
    put(mx + 8, my, 999, ISITEM); /* a number without a picture */
    put(mx + 1, my, 300, ISITEM); /* the rock he faces */
    put(mx, my + 1, 300, ISITEM); /* and the ones beside him */
    client().world.pl.dir = 1;
    CHECK(at_tile(mx + 3, my) == "200");
    CHECK(at_tile(mx + 5, my) == "300");

    client().settings.pdata.hide = 1;
    CHECK(at_tile(mx + 3, my) == "150");
    CHECK(at_tile(mx - 3, my + 3) == "200");
    CHECK(at_tile(mx + 4, my) == "210");
    CHECK(at_tile(mx + 5, my) == "151");
    CHECK(at_tile(mx + 6, my) == "151");
    CHECK(at_tile(mx + 7, my) == "151");
    CHECK(at_tile(mx + 8, my) == "999");
    CHECK(at_tile(mx + 1, my) == "300");
    CHECK(at_tile(mx, my + 1) == "151");
    client().world.pl.dir = 4;
    CHECK(at_tile(mx, my + 1) == "300");
    CHECK(at_tile(mx + 1, my) == "151");
    put(mx - 1, my, 300, ISITEM);
    put(mx, my - 1, 300, ISITEM);
    client().world.pl.dir = 2;
    CHECK(at_tile(mx - 1, my) == "300");
    client().world.pl.dir = 3;
    CHECK(at_tile(mx, my - 1) == "300");
    client().world.pl.dir = 1;
    put(mx + 1, my, 200); /* what cannot be looked at has nothing to show him: it stays low */
    CHECK(at_tile(mx + 1, my) == "150");
    put(mx + 3, my, 200, ISITEM); /* what can be looked at stays up, to be used (a wall to climb) */
    CHECK(at_tile(mx + 3, my) == "200");
}

TEST_CASE("draw list: the decoration lies over the foreground and the item over both, each picture moved on its own")
{
    DrawList l;
    cmap *t = fresh_map();
    const int x = 5, y = 7;
    cmap &here = t[x + y * MAPX];

    KnownSprites sprites;

    sprites.own().read();
    here.back = 100, here.obj1 = 200, here.obj2 = 300;
    here.fg_sprite = 1242;
    here.decor = 400;
    here.decor_x = -5, here.decor_y = -18;
    here.it_x = 3, here.it_y = -20;
    here.it_alpha = 90;
    here.light = 4;
    CHECK(at_tile(x, y) == "100:4 1242:4 400:4 200:4 300:4");
    client().world.pl.misc_action = DR_PICKUP;
    client().world.pl.misc_target1 = here.x, client().world.pl.misc_target2 = here.y;
    gather_world(l, 1);
    for (const DrawItem &it : l.items) {
        if (it.x != x || it.y != y || it.kind != DrawItem::Sprite) {
            continue;
        }
        const bool decor = it.nr == 400,
                   item = it.nr == 200 || it.nr == picture(Picture::mark_pick_up); /* the mark is on the item */

        INFO("sprite ", it.nr);
        CHECK(it.shift_x == (decor ? -5 : item ? 3 : 0));
        CHECK(it.shift_y == (decor ? -18 : item ? -20 : 0));
        CHECK(it.alpha == (it.nr == 200 ? 90 : 0));
        CHECK(it.xoff == client().screen.xoff); /* they all stand on the tile */
    }
    /* what is under the mouse is the item, not the table */
    client().world.pl.misc_action = 0;
    client().input.hightlight = HL_MAP;
    client().screen.tile_x = x, client().screen.tile_y = y;
    client().screen.tile_type = 1;
    CHECK(at_tile(x, y) == "100:4 1242:4 400:4 200:20 300:4");
    client().screen.tile_type = 3; /* where the held thing goes: the table */
    CHECK(at_tile(x, y) == "100:4 1242:20 400:4 200:4 300:4");
}

TEST_CASE("draw list: what lies on a long table is drawn after the table tiles in front, which would cover it")
{
    DrawList l;
    cmap *t = fresh_map();

    KnownSprites sprites;

    sprites.own().read();
    const int mark = picture(Picture::mark_pick_up);
    for (int x = 5; x <= 7; x++) {
        for (int y = 6; y <= 7; y++) {
            t[x + y * MAPX].fg_sprite = 1242;
            t[x + y * MAPX].flags = ISSURFACE;
        }
    }
    t[5 + 7 * MAPX].obj1 = 200; /* the table's far left corner: five of its tiles come later */
    t[5 + 7 * MAPX].flags |= ISITEM;
    t[6 + 7 * MAPX].decor = 400;
    t[7 + 6 * MAPX].obj1 = 201; /* the nearest corner */
    client().world.pl.misc_action = DR_PICKUP;
    client().world.pl.misc_target1 = t[5 + 7 * MAPX].x, client().world.pl.misc_target2 = t[5 + 7 * MAPX].y;
    gather_world(l, 1);

    std::string order;
    for (const DrawItem &it : l.items) {
        if (it.kind == DrawItem::Sprite &&
            (it.nr == 1242 || it.nr == 200 || it.nr == 201 || it.nr == 400 || it.nr == mark)) {
            order += (order.empty() ? "" : " ") + std::to_string(it.nr) + "@" + std::to_string(it.x) + "," +
                     std::to_string(it.y);
        }
    }
    /* rows from y high to low, x low to high: each thing comes after the last table tile in front of its own */
    CHECK(order == "1242@5,7 1242@6,7 1242@7,7 1242@5,6 1242@6,6 200@5,7 " + std::to_string(mark) +
                           "@5,7 1242@7,6 400@6,7 201@7,6");
}

TEST_CASE("draw list: Hide lowers a wall and what hangs on it goes, a table keeps what lies on it")
{
    KnownSprites sprites;
    cmap *t = fresh_map();
    const int mx = TILEX / 2, my = TILEY / 2;

    sprites.add(500, "scenery/walls/stone").add(450, "scenery/walls/stone.low");
    sprites.add(510, "scenery/tables/oak").add(511, "scenery/tables/oak_middle").read();
    cmap &wall = t[mx + 3 + my * MAPX], &table = t[mx + 5 + my * MAPX], &behind = t[mx - 3 + (my + 3) * MAPX];

    for (cmap *c : {&wall, &table, &behind}) {
        c->fg_sprite = 500;
        c->decor = 400;
    }
    wall.flags = behind.flags = ISWALL;
    table.fg_sprite = 510;
    table.flags = ISITEM;
    table.obj1 = 200;
    CHECK(at_tile(mx + 3, my) == "500 400");
    client().settings.pdata.hide = 1;
    CHECK(at_tile(mx + 3, my) == "450");
    CHECK(at_tile(mx + 5, my) == "510 400 200"); /* never the piece of table with the next number */
    table.fg_sprite = 500;
    CHECK(at_tile(mx + 5, my) == "450 400 200"); /* an item does not keep the foreground up */
    CHECK(at_tile(mx - 3, my + 3) == "500 400"); /* behind the player nothing is in the way */
}

TEST_CASE("draw list: trees are hidden with the trees, walls and all else that has a low picture with the walls")
{
    KnownSprites sprites;
    cmap *t = fresh_map();
    const int x = TILEX / 2 + 3, y = TILEY / 2;
    Settings &set = client().settings;

    sprites.add(500, "scenery/walls/stone").add(450, "scenery/walls/stone.low");
    sprites.add(600, "scenery/trees/oak").add(650, "scenery/trees/oak.low").add(610, "scenery/trees/palm");
    sprites.add(700, "scenery/pillars/round").add(750, "scenery/pillars/round.low").read();
    int at = 0;
    for (int nr : {500, 600, 610, 700}) {
        cmap &here = t[x + (y + at++) * MAPX];
        here.fg_sprite = nr;
        here.decor = 400;
        here.flags = ISWALL; /* (a tree blocks the sight as a wall does) */
    }
    t[x + (y + at) * MAPX].obj1 = 600; /* a tree that is an item */
    const auto seen = [&](bool walls, bool trees) {
        std::string s;

        set.pdata.hide = walls;
        set.hide_trees = trees;
        for (int n = 0; n <= at; n++) {
            s += (n ? ", " : "") + at_tile(x, y + n);
        }
        return s;
    };
    CHECK(seen(false, false) == "500 400, 600 400, 610 400, 700 400, 600");
    CHECK(seen(true, false) == "450, 600 400, 610 400, 750, 600");
    CHECK(seen(false, true) == "500 400, 650, 610, 700 400, 650");
    CHECK(seen(true, true) == "450, 650, 610, 750, 650");
}

TEST_CASE("draw list: what Hide lowers keeps the shadow of its full picture, so none comes and goes as he walks about")
{
    KnownSprites sprites;
    cmap *t = fresh_map();
    const int x = TILEX / 2 + 3, y = TILEY / 2;
    cmap &here = t[x + y * MAPX];

    sprites.add(200, "things/pillar").add(150, "things/pillar.low");
    sprites.add(500, "scenery/trees/oak").add(450, "scenery/trees/oak.low").read();
    here.fg_sprite = 500;
    here.obj1 = 200;
    for (const bool hide : {false, true}) {
        DrawList l;
        std::string drawn, throws;

        client().settings.pdata.hide = client().settings.hide_trees = hide;
        gather_world(l, 1);
        for (const DrawItem &it : l.items) {
            if (it.x == x && it.y == y && it.kind == DrawItem::Sprite) {
                drawn += std::to_string(it.nr) + " ";
                throws += std::to_string(it.casts) + " ";
            }
        }
        CHECK(drawn == (hide ? "450 150 " : "500 200 "));
        CHECK(throws == "500 200 ");
    }
}

TEST_CASE("draw list: a floor that twinkles does so for a moment, each tile in its own time")
{
    KnownSprites sprites;
    cmap *t = fresh_map();
    cmap &here = t[5 + 7 * MAPX], &still = t[6 + 7 * MAPX];
    int seen = 0, stirred = 0;

    for (int i = 0; i < 5; i++) {
        sprites.add(16980 + i, "ground/twinkle." + std::to_string(i + 1));
        sprites.add(16990 + i, "ground/street." + std::to_string(i + 1));
    }
    sprites.say("ground/twinkle", "twinkles = \"yes\"").read();
    here.back = 16980;
    still.back = 16990;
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
            stirred += it.nr > 16990 && it.nr < 16995;
        }
    }
    CHECK(seen == 1);
    CHECK(stirred == 0); /* pictures alone do not make it twinkle */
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
                text = l.names[(size_t)it.name];
                CHECK(it.x == 3);
                CHECK(it.y == 3);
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

TEST_CASE("draw list: the names lie over everything in the world, the weather too, but not over the stone round it")
{
    DrawList l;
    cmap *t = fresh_map();
    std::array<unsigned char, ZE_KINDS> mist = {};

    mist[ZE_FOG] = 100;
    client().world.zones.set(4, mist);
    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].zone = 4;
    }
    for (int n : {5 + 5 * MAPX, 9 + 9 * MAPX}) {
        t[n].ch_nr = (unsigned short)(n + 1);
        t[n].obj2 = 3000;
    }
    t[6 + 4 * MAPX].obj1 = 700; /* in front of the first one */
    client().settings.pdata.show_names = 1;
    client().world.fog.update(client().world.map, client().world.zones);
    gather_world(l, 1);
    REQUIRE(count(l, DrawItem::Name) == 2);
    const size_t end = l.items.size();
    CHECK(l.items[end - 1].kind == DrawItem::Mask);
    CHECK(l.items[end - 2].kind == DrawItem::Name);
    CHECK(l.items[end - 3].kind == DrawItem::Name);
    CHECK(is(l.items[end - 4], Weather::Fog));
    CHECK(l.items[end - 2].ch != 0); /* it still moves with its character */
}

TEST_CASE("draw list: a quest's mark stands over its character with the names, whether those are shown or not")
{
    DrawList l;
    cmap *t = fresh_map();
    CallRenderer r;

    t[5 + 5 * MAPX].ch_nr = 9;
    t[5 + 5 * MAPX].obj2 = 3000;
    t[5 + 5 * MAPX].ch_mark = merc_QuestMark_QUEST_READY;
    t[7 + 7 * MAPX].ch_mark = merc_QuestMark_QUEST_READY; /* nobody stands there */
    client().settings.pdata.show_names = client().settings.pdata.show_proz = 0;
    gather_world(l, 1);
    REQUIRE(count(l, DrawItem::QuestMark) == 1);
    CHECK(l.items[l.items.size() - 2].kind == DrawItem::QuestMark);
    CHECK(l.items[l.items.size() - 2].ch == 9); /* it moves with its character */
    submit_draw_list(l, r);
    const auto marks = [&r] {
        std::string s;
        for (const Call &c : r.calls) {
            s += c.what == 'm' ? c.text : "";
        }
        return s;
    };
    CHECK(marks() == "?");
    r.calls.clear();
    t[5 + 5 * MAPX].ch_mark = merc_QuestMark_QUEST_OFFERED;
    gather_world(l, 1);
    submit_draw_list(l, r);
    CHECK(marks() == "!");
}

TEST_CASE("draw list: a tile the server marks unseen is drawn like any other")
{
    DrawList l;
    cmap *t = fresh_map();

    t[0].flags = INVIS;
    t[0].obj1 = 55;
    t[1].obj1 = 56;
    gather_world(l, 1);
    CHECK(std::count_if(l.items.begin(), l.items.end(), [](const DrawItem &it) { return it.nr == 55; }) == 1);
}

TEST_CASE("draw list: clouds and rain are items of the list, the rings on the ground before the objects")
{
    DrawList l;
    cmap *t = fresh_map();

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
    REQUIRE(count(l, DrawItem::Reflection) == 1);
    for (const DrawItem &it : l.items) {
        if (it.kind == DrawItem::Reflection) {
            CHECK(it.nr == 3000);
            CHECK(it.wet == 179); /* 70% of 255 */
            CHECK(it.ch == 9);    /* it moves with the character */
        }
    }

    t[m].flags |= ROOFED; /* under a roof there is no wet ground, so no reflection */
    client().world.puddles.update(client().world.map, client().world.zones);
    gather_world(l, 1);
    CHECK(count(l, DrawItem::Reflection) == 0);
}

TEST_CASE("draw list: submit calls the renderer in the list's order")
{
    DrawList l;
    CallRenderer r;
    cmap *t = fresh_map();
    const int m = 2 + 2 * MAPX;

    t[m].back = 11;
    t[m].obj1 = 22;
    gather_world(l, 1);
    submit_draw_list(l, r);
    REQUIRE(r.calls.size() + 1 == l.items.size()); /* the mask is not one of the recorded calls */
    for (size_t i = 0; i < r.calls.size(); i++) {
        CHECK(r.calls[i].what == 's');
        CHECK(r.calls[i].a == l.items[i].nr);
        const ui_point foot = iso_foot(client().layout, l.items[i].x, l.items[i].y, l.items[i].xoff, l.items[i].yoff);
        CHECK(r.calls[i].foot.x == foot.x);
        CHECK(r.calls[i].foot.y == foot.y);
    }
}

TEST_CASE("draw list: everything goes to the renderer with all it needs")
{
    struct Told : NullRenderer {
        std::string all;
        Foot at = {0, 0}; /* where the items stand */
        void spell(int kind, int age16, bool front, Foot foot, int body) override
        {
            say("spell", foot, {kind, age16, front, body});
        }
        void reflection(const WorldSprite &what, Foot foot, int wet) override
        {
            say("reflection", foot, {what.nr, (int)what.effect, wet});
        }
        void sprite(const WorldSprite &what, Foot foot) override
        {
            say("sprite", foot, {what.nr, (int)what.effect, what.alpha, (int)what.tint});
        }
        void floor(int nr, unsigned int effect, Foot foot) override
        {
            say("floor", foot, {nr, (int)effect});
        }
        void shadow(const Caster &thing, Foot foot, int source) override
        {
            say("shadow", foot, {thing.nr, source});
        }
        void name(const char *text, Foot foot) override
        {
            say(text, foot, {});
        }
        void wind(int direction, int strength) override
        {
            say("wind", at, {direction, strength});
        }
        void weather(Weather what, const WeatherGrid &, Foot first) override
        {
            say("weather", first, {(int)what});
        }
        void view_mask(Foot first, int x, int y, int w, int h) override
        {
            const ui_rect &world = client().layout.world;
            const bool whole = x == world.x && y == world.y && w == world.w && h == world.h;

            say("mask", first, {whole});
        }
        void say(const std::string &what, Foot foot, std::initializer_list<int> numbers)
        {
            all += what;
            for (int n : numbers) {
                all += " " + std::to_string(n);
            }
            all += foot.x == at.x && foot.y == at.y ? "\n" : " in the wrong place\n";
        }
    } told;
    DrawList l;
    DrawItem it;
    auto add = [&](DrawItem::Kind kind, auto set) {
        DrawItem one = it;

        one.kind = kind;
        set(one);
        l.items.push_back(one);
    };

    fresh_map();
    client().world.wind.direction = 90;
    client().world.wind.strength = 60;
    it.x = 1, it.y = 2, it.xoff = 3, it.yoff = 4, it.nr = 300, it.effect = 5;
    const ui_point foot = iso_foot(client().layout, 1, 2, 3, 4);
    told.at = {foot.x, foot.y};
    l.names = {"Joe", "Ann"};
    l.shadows.push_back({{300}, 1, 2, 3, 4, 7});
    add(DrawItem::Floor, [](DrawItem &) {});
    add(DrawItem::Spell, [](DrawItem &i) { i.spell = 7, i.age16 = 40, i.front = true; });
    add(DrawItem::Sprite, [](DrawItem &i) { i.alpha = 128, i.tint = 0x102030; });
    add(DrawItem::Reflection, [](DrawItem &i) { i.wet = 200; });
    add(DrawItem::Name, [](DrawItem &i) { i.name = 1; });
    for (Weather carried : {Weather::Rain, Weather::Snow, Weather::Embers, Weather::Clouds}) { /* by the wind */
        add(DrawItem::Weather, [&](DrawItem &i) { i.weather = carried; });
    }
    add(DrawItem::Weather, [](DrawItem &i) { i.weather = Weather::Fog; });
    add(DrawItem::Mask, [](DrawItem &) {});
    submit_draw_list(l, told);
    CHECK(told.all == "shadow 300 7\nfloor 300 5\nspell 7 40 1 300\nsprite 300 5 128 1056816\n"
                      "reflection 300 5 200\nAnn\nwind 90 60\nweather 3\nwind 90 60\nweather 5\n"
                      "wind 90 60\nweather 7\nwind 90 60\nweather 1\nweather 0\nmask 1\n");
}

TEST_CASE("draw list: the shadows on a wall come after it and what hangs on it, before what stands in front")
{
    struct Order : NullRenderer {
        std::string all;
        SpriteShape shape(int) override
        {
            return {0, 4, 31, 63, 64};
        }
        void sprite(const WorldSprite &what, Foot) override
        {
            all += std::to_string(what.nr) + " ";
        }
        void shadow_on_wall(const Caster &thing, Foot, int source, int x, int y, bool to_x, int high) override
        {
            all += "(" + std::to_string(thing.nr) + " from " + std::to_string(source) + " on " + std::to_string(x) +
                   "," + std::to_string(y) + (to_x ? "x " : "y ") + std::to_string(high) + ") ";
        }
    } order;
    DrawList l;
    const ArtForms before = client().forms;
    auto add = [&](int nr, int x, int y, bool on_wall = false) {
        DrawItem it;

        it.nr = nr, it.x = x, it.y = y, it.on_wall = on_wall;
        l.items.push_back(it);
    };

    fresh_map();
    client().forms.set(900, {.form = ArtForm::Wall});
    add(900, 4, 9);
    add(900, 5, 7);
    add(400, 5, 7, true); /* a picture on it */
    add(300, 5, 6);
    l.on_walls = {{{{300}, 5, 6, 0, 0, 2}, 5, 7, false}, {{{301}, 5, 6, 0, 0, -1}, 5, 7, true}};
    submit_draw_list(l, order);
    CHECK(order.all == "900 900 400 (300 from 2 on 5,7y 44) (301 from -1 on 5,7x 44) 300 ");
    client().forms = before;
}

TEST_CASE("minimap: a tile has the colour of what stands on it, else of its floor, and keeps what was seen there")
{
    CallRenderer r;
    cmap *t = fresh_map();
    WorldCopy &w = client().world;
    auto cell = [&](const cmap &tile) -> color_t & {
        return w.xmap[tile.y + tile.x * 1024];
    };
    cmap &floor = t[0], &thing = t[1], &me = t[TILEX / 2 + TILEY / 2 * MAPX];

    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].x = (unsigned short)(100 + n % TILEX);
        t[n].y = (unsigned short)(200 + n / TILEX);
        t[n].back = 11;
        cell(t[n]) = 0;
    }
    thing.obj1 = 22;
    colour_minimap(r);
    CHECK(cell(floor) == 1011);
    CHECK(cell(thing) == 1022);
    CHECK(cell(me) == XMAP_PLAYER);

    const unsigned int version = w.xmap_version;
    colour_minimap(r); /* nothing has changed: the picture of it can stay */
    CHECK(w.xmap_version == version);
    thing.fg_sprite = 24; /* a table under it */
    colour_minimap(r);
    CHECK(cell(thing) == 1024);
    thing.fg_sprite = 0;
    colour_minimap(r);
    CHECK(cell(thing) == 1022);
    const unsigned int later = w.xmap_version;
    thing.obj1 = 0; /* taken away: its colour stays */
    cell(floor) = 77;
    colour_minimap(r);
    CHECK(cell(thing) == 1022);
    CHECK(cell(floor) == 77);
    CHECK(w.xmap_version == later);
    cell(floor) = XMAP_PLAYER; /* the player has left it */
    colour_minimap(r);
    CHECK(cell(floor) == 1011);
    CHECK(w.xmap_version != version);
    floor.x = 1024; /* no place on the map */
    floor.obj1 = 33;
    colour_minimap(r);
    CHECK(cell(thing) == 1022);
}

TEST_CASE("draw list: fog is the last item, only when some tile has fog, with the world's offset")
{
    DrawList l;
    CallRenderer r;
    cmap *t = fresh_map();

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
    const ui_point first = iso_foot(client().layout, 0, 0, -176, 5);
    CHECK(r.calls.back().foot.x == first.x);
    CHECK(r.calls.back().foot.y == first.y);
    /* the first tile: full fog, its own light, no shelter */
    CHECK(r.calls.back().first == std::vector<int>{255, t[0].light, 0});
}

TEST_CASE("draw list: the renderer is told how the world is looked at, and when it ends")
{
    DrawList l;
    CallRenderer r;
    cmap *t = fresh_map();
    int cx, cy;

    t[0].x = 321, t[0].y = 654;
    client().layout.world_zoom = 2.0f;
    submit_draw_list(l, r);
    client().layout.world_zoom = 1.0f;
    ui_zoom_centre(&cx, &cy);
    REQUIRE(r.views.size() == 1);
    CHECK(r.views[0].zoom == 2.0f);
    CHECK(r.views[0].zoom_x == cx);
    CHECK(r.views[0].zoom_y == cy);
    CHECK(r.views[0].map_x == 321);
    CHECK(r.views[0].map_y == 654);
    CHECK(r.ended == 1);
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
    t[open_at].fg_sprite = 20001; /* a wall and what hangs on it */
    t[open_at].decor = 20002;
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
        if (it.kind == DrawItem::Sprite && (it.nr == 20001 || it.nr == 20002)) {
            CHECK(((it.effect & (1 << 10)) != 0) == (it.nr == 20001)); /* none settles on what hangs there */
        }
        if (it.kind != DrawItem::Sprite || it.nr != 20000) {
            continue;
        }
        const bool white = (it.effect & (1 << 10)) != 0;

        if (white) {
            CHECK(((it.effect >> FX_SNOW_DEPTH_AT) & 255) > 200); /* deep: the zone has 100%, only its tent thins it */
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
}

TEST_CASE("draw list: the tiles around the window are drawn too, and the last item masks them")
{
    DrawList l;

    fresh_map();
    gather_world(l, 1);
    CHECK(l.items.back().kind == DrawItem::Mask);
    CHECK(count(l, DrawItem::Mask) == 1);
    CHECK(l.items.size() == (size_t)TILEX * TILEY + 1); /* floor, object and character of each tile */
}

TEST_CASE("draw list: the mask stays put while the player steps within his tile and the world's offset follows")
{
    DrawList a, b;
    cmap *t = fresh_map();
    const int mid = (TILEX / 2) + (TILEY / 2) * MAPX;

    client().screen.xoff = -176;
    client().screen.yoff = 0;
    gather_world(a, 1);
    t[mid].obj_xoff = 6; /* a step later: the world is drawn 6 pixels back, the window is not */
    t[mid].obj_yoff = -3;
    client().screen.xoff = -176 - 6;
    client().screen.yoff = 3;
    gather_world(b, 1);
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

TEST_CASE("draw list: trees, bushes and flowers carry how they sway, walls do not")
{
    KnownSprites sprites;
    DrawList l;
    cmap *t = fresh_map();
    const int tree_at = 6 + 6 * MAPX, bush_at = 7 + 6 * MAPX, flower_at = 8 + 6 * MAPX, wall_at = 9 + 6 * MAPX;

    for (int n = 0; n < TILEX * TILEY; n++) {
        t[n].ba_sprite = 500;
        t[n].x = (unsigned short)(100 + n % MAPX);
        t[n].y = (unsigned short)(100 + n / MAPX);
    }
    sprites.add(1238, "scenery/trees/oak")
            .add(1239, "scenery/trees/oak.low")
            .say("scenery/trees/oak", "sways = \"tree\"");
    sprites.add(1112, "things/bush").say("things/bush", "sways = \"bush\"");
    sprites.add(336, "things/flower")
            .say("things/flower", "sways = \"plant\"")
            .add(20000, "scenery/walls/stone")
            .read();
    t[tree_at].fg_sprite = 1238;
    t[bush_at].obj1 = 1112;
    t[flower_at].obj1 = 336;
    t[wall_at].fg_sprite = 20000;
    t[TILEX / 2 + 3 + TILEY / 2 * MAPX].fg_sprite = 1238; /* before the player */
    gather_world(l, 1);

    auto group_of = [&](const DrawList &list, int sprite) {
        for (const DrawItem &it : list.items) {
            if (it.kind == DrawItem::Sprite && it.nr == sprite) {
                return (unsigned)it.effect >> FX_SWAY_AT & FX_SWAY_MASK;
            }
        }
        return 99u;
    };
    CHECK(group_of(l, 1238) == (unsigned)SpriteSway::Tree);
    CHECK(group_of(l, 1112) == (unsigned)SpriteSway::Bush);
    CHECK(group_of(l, 336) == (unsigned)SpriteSway::Plant);
    CHECK(group_of(l, 20000) == 0);
    client().settings.pdata.hide = client().settings.hide_trees = 1;
    DrawList hidden;
    gather_world(hidden, 1);
    CHECK(group_of(hidden, 1239) == 0); /* a stump stays still */
}

TEST_CASE("draw list: a spell picture is drawn behind and in front of its character")
{
    cmap *t = fresh_map();
    const int m = 5 + 7 * MAPX;

    t[m].obj2 = 300;
    t[m].ch_nr = 77;
    t[m].spell = 1;
    client().world.ticker = 100;
    client().world.spell_fx.start(77, 1, 98);
    client().screen.interp_f = 0.5f;

    DrawList l;
    gather_world(l, 1);
    std::vector<DrawItem> mine;
    for (const DrawItem &it : l.items) {
        if (it.x == 5 && it.y == 7) {
            mine.push_back(it);
        }
    }
    /* the picture twice: behind and in front of the character's sprite */
    std::vector<DrawItem> pics;
    for (const DrawItem &it : mine) {
        if (it.kind == DrawItem::Spell) {
            pics.push_back(it);
        }
    }
    REQUIRE(pics.size() == 2);
    CHECK_FALSE(pics[0].front);
    CHECK(pics[0].spell == 1);
    CHECK(pics[0].nr == 300);
    CHECK(pics[0].age16 == 40); /* 2.5 ticks old */
    CHECK(pics[1].front);
    size_t back = 0, front = 0, sprite = 0, n = 0;
    for (const DrawItem &it : mine) {
        back = it.kind == DrawItem::Spell && !it.front ? n : back;
        front = it.kind == DrawItem::Spell && it.front ? n : front;
        sprite = it.kind == DrawItem::Sprite && it.nr == 300 ? n : sprite;
        n++;
    }
    CHECK(back < sprite);
    CHECK(sprite < front);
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
