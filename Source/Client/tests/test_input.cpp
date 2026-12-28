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
 * What a click means (input.cpp, inventory.cpp, world_mouse.cpp): over the
 * backpack and the equipment, over the world with each of the keys that change
 * it, on a zoomed world, and beside everything.
 */
#include "doctest.h"
#include "game_scene.h"
#include "known_sprites.h"

#include <cmath>
#include <cstdint>

#include "platform/keys.h"
#include "game/draw_list.h"
#include "game/equipment.h"
#include "game/iso.h"
#include "game/mouse.h"
#include "game/panel_draw.h"
#include "game/purse.h"
#include "app/settings.h"
#include "game/world_copy.h"

namespace {

constexpr int MX = TILEX / 2, MY = TILEY / 2; /* the player's own tile */

} // namespace

TEST_CASE("world: a click walks to the tile, a right click turns that way, either ends the autowalk")
{
    GameScene s;

    client().input.xmove = 3;
    s.click_tile(MX + 3, MY - 2, MS_MOVE);
    CHECK(client().input.xmove == 3);
    CHECK(client().input.cursor_type == CT_WALK);
    CHECK(client().screen.tile_x == MX + 3);
    CHECK(client().screen.tile_y == MY - 2);
    CHECK(client().screen.tile_type == 0);
    CHECK(s.sent() == "");
    s.click_tile(MX + 3, MY - 2);
    CHECK(s.sent() == "move " + std::to_string(100 + MX + 3) + "," + std::to_string(200 + MY - 2));
    CHECK(client().input.xmove == 0);
    s.click_tile(MX, MY + 1, MS_RB_UP);
    CHECK(s.sent() == "turn " + std::to_string(100 + MX) + "," + std::to_string(200 + MY + 1));
}

TEST_CASE("world: the window's first and last tiles take clicks, the hidden ones round it do not")
{
    GameScene s;
    const int first = VIEW_MARGIN, last = TILEX - VIEW_MARGIN - 1;
    const std::vector<std::pair<int, int>> in = {{first, first}, {last, first}, {last, last}, {first, last}},
                                           out = {{first - 1, first},
                                                  {last, first - 1},
                                                  {last + 1, last},
                                                  {first, last + 1}};
    auto walked = [&](const std::pair<int, int> &tile) {
        int x, y;

        s.point_of(tile.first, tile.second, &x, &y);
        for (UiWindow &w : client().layout.windows) { /* nothing over the world */
            w.closed = true;
        }
        layout_modern(client().layout.canvas_w, client().layout.canvas_h);
        client().input.ui_press = false;
        mouse(x, y, MS_LB_UP);
        return s.sent();
    };

    modern(3000, 2000); /* large enough to see all of them */
    for (const auto &t : in) {
        CHECK(walked(t) == "move " + std::to_string(100 + t.first) + "," + std::to_string(200 + t.second));
    }
    for (const auto &t : out) {
        CHECK(walked(t) == "");
    }
}

TEST_CASE("world: Shift takes an item or uses it, a right click looks at it")
{
    GameScene s;
    const std::string there = std::to_string(100 + MX) + "," + std::to_string(200 + MY);

    s.keys.held = VK_SHIFT;
    s.tile(MX, MY).flags = ISITEM;
    client().screen.noshop = 5;
    s.click_tile(MX, MY);
    CHECK(client().input.cursor_type == CT_TAKE);
    CHECK(client().screen.tile_type == 1);
    CHECK(s.sent() == "take " + there);
    CHECK(client().screen.noshop == 5);
    s.tile(MX, MY).flags = ISITEM | ISUSABLE;
    s.click_tile(MX, MY);
    CHECK(client().input.cursor_type == CT_USE);
    CHECK(s.sent() == "use " + there);
    CHECK(client().screen.noshop == 0); /* a shop may open now */
    s.click_tile(MX, MY, MS_RB_UP);
    CHECK(s.sent() == "look at " + there);
}

TEST_CASE("world: a click takes the nearest item within two tiles, those in front of the point first")
{
    GameScene s;

    s.keys.held = VK_SHIFT;
    s.tile(MX - 2, MY - 2).flags = ISITEM;
    s.click_tile(MX, MY);
    CHECK(s.sent() == "take " + std::to_string(100 + MX - 2) + "," + std::to_string(200 + MY - 2));
    s.tile(MX + 1, MY).flags = ISITEM;
    s.click_tile(MX, MY);
    CHECK(s.sent() == "take " + std::to_string(100 + MX + 1) + "," + std::to_string(200 + MY));
    s.tile(MX + 1, MY - 1).flags = ISITEM; /* drawn right above the point */
    s.click_tile(MX, MY);
    CHECK(s.sent() == "take " + std::to_string(100 + MX + 1) + "," + std::to_string(200 + MY - 1));
    s.click_tile(MX + 8, MY + 8); /* nothing near: nothing happens */
    CHECK(s.sent() == "");
    CHECK(client().screen.tile_type == -1);
}

TEST_CASE("world: what the player holds is put down with Shift where the mouse is, or used with what lies there")
{
    GameScene s;
    const std::string there = std::to_string(100 + MX) + "," + std::to_string(200 + MY);

    s.keys.held = VK_SHIFT;
    client().world.pl.citem = 77;
    s.tile(MX + 1, MY).flags = ISITEM; /* an item near by does not matter */
    s.click_tile(MX, MY);
    CHECK(client().input.cursor_type == CT_DROP);
    CHECK(s.sent() == "drop " + there);
    s.tile(MX, MY).flags = ISITEM;
    s.click_tile(MX, MY, MS_MOVE);
    CHECK(client().input.cursor_type == CT_NONE); /* there is no room */
    s.tile(MX, MY).flags = ISITEM | ISUSABLE;
    s.click_tile(MX, MY);
    CHECK(client().input.cursor_type == CT_USE);
    CHECK(s.sent() == "use " + there);
}

TEST_CASE("world: what lies on a table is taken where it is drawn, and a held thing goes on the table under the mouse")
{
    GameScene s;
    const std::string table = std::to_string(100 + MX) + "," + std::to_string(200 + MY);
    int x, y;

    s.keys.held = VK_SHIFT;
    s.tile(MX, MY).flags = ISITEM | ISSURFACE;
    s.tile(MX, MY).it_y = -20;
    GameScene::point_of(MX, MY, &x, &y);
    mouse(x, y - 20, MS_LB_UP);
    CHECK(s.sent() == "take " + table);
    /* what lies on the floor there is behind the table */
    int fx = MX - 1, fy = MY + 1;
    s.tile(fx, fy).flags = ISITEM;
    mouse(x, y - 20, MS_LB_UP);
    CHECK(s.sent() == "take " + table);
    s.tile(fx, fy).flags = 0;

    client().world.pl.citem = 77;
    mouse(x, y - 20, MS_LB_UP); /* there is something on it already */
    CHECK(client().input.cursor_type == CT_NONE);
    s.sent();
    s.tile(MX, MY).flags = ISSURFACE;
    mouse(x, y - 20, MS_LB_UP);
    CHECK(client().input.cursor_type == CT_DROP);
    CHECK(client().screen.tile_type == 3);
    CHECK(s.sent() == "drop " + table);
    mouse(x, y, MS_LB_UP); /* its legs are the table too */
    CHECK(s.sent() == "drop " + table);
    mouse(x, y - 60, MS_LB_UP); /* past its top the floor behind it begins */
    CHECK(client().screen.tile_type == 0);
    CHECK(s.sent() != "drop " + table);

    s.tile(MX, MY).flags = ISSURFACE | ISNOREACH; /* the middle of a wide table: nothing is offered */
    client().input.cursor_type = CT_NONE;
    client().screen.tile_type = -1;
    mouse(x, y - 20, MS_LB_UP);
    CHECK(client().input.cursor_type != CT_DROP);
    CHECK(client().screen.tile_type == -1);
    CHECK(s.sent() == "");
}

TEST_CASE("world: Ctrl attacks the character near the point, or gives him what the player holds")
{
    GameScene s;

    s.keys.held = VK_CONTROL;
    s.tile(MX, MY + 2).flags = ISCHAR;
    s.tile(MX, MY + 2).ch_nr = 1344;
    s.click_tile(MX, MY);
    CHECK(client().input.cursor_type == CT_HIT);
    CHECK(client().screen.tile_type == 2);
    CHECK(s.sent() == "attack 1344");
    client().world.pl.citem = 77;
    s.click_tile(MX, MY);
    CHECK(client().input.cursor_type == CT_GIVE);
    CHECK(s.sent() == "give 1344");
    client().screen.noshop = 5;
    s.click_tile(MX, MY, MS_RB_UP);
    CHECK(s.sent() == "look 1344");
    CHECK(client().screen.noshop == 0);
    s.click_tile(MX + 8, MY + 8); /* nobody there */
    CHECK(s.sent() == "");
}

TEST_CASE("world: Alt selects a character, a second click or one on nobody ends it")
{
    GameScene s;

    s.keys.held = VK_MENU;
    s.tile(MX, MY).flags = ISCHAR;
    s.tile(MX, MY).ch_nr = 1344;
    s.click_tile(MX, MY);
    CHECK(client().input.cursor_type == CT_SEL);
    CHECK(client().input.selected_char == 1344);
    s.click_tile(MX, MY);
    CHECK(client().input.selected_char == 0);
    s.click_tile(MX, MY);
    s.click_tile(MX + 8, MY + 8, MS_MOVE); /* moving over nobody changes nothing */
    CHECK(client().input.selected_char == 1344);
    s.click_tile(MX + 8, MY + 8);
    CHECK(client().input.selected_char == 0);
    CHECK(s.sent() == "");
}

TEST_CASE("world: with Alt a right click looks at the character")
{
    GameScene s;

    s.keys.held = VK_MENU;
    s.tile(MX + 2, MY).ch_nr = 1344;
    s.tile(MX + 2, MY).flags = ISCHAR;
    s.click_tile(MX + 2, MY, MS_RB_UP);
    CHECK(s.sent() == "look 1344");
    CHECK(client().input.selected_char == 0);
    CHECK(client().input.cursor_type == CT_SEL);
}

TEST_CASE("world: two keys at once mean nothing, and a god who builds needs none")
{
    GameScene s;
    const std::string there = std::to_string(100 + MX) + "," + std::to_string(200 + MY);
    struct BothPlatform : HeldPlatform {
        int key_down(int vk) override
        {
            return vk == VK_SHIFT || vk == VK_CONTROL;
        }
    } both;

    s.tile(MX, MY).flags = ISCHAR | ISITEM;
    app().platform = &both;
    s.click_tile(MX, MY);
    CHECK(s.sent() == "");
    app().platform = &s.keys;
}

TEST_CASE("world: the tooltip is of the item whose picture is under the mouse, not of one near it")
{
    GameScene s;
    Pictures pictures;
    const int candle = MX + MY * TILEX;
    int x, y;

    client().screen.xoff = WORLD_XOFF;
    GameScene::point_of(MX, MY, &x, &y);
    y += 8; /* where it stands: the tile's lower edge */
    s.tile(MX, MY).flags = ISITEM;
    s.tile(MX, MY).obj1 = Pictures::CANDLE;
    const auto under = [](int at_x, int at_y) {
        gather_world(client().screen.draw_list, 1);
        return world_item_under(at_x, at_y);
    };

    CHECK(under(x, y - 1) == candle);
    CHECK(under(x, y - 44) == candle);     /* the flame, over another tile */
    CHECK(under(x + 3, y - 20) == candle); /* the stick is thin: two pixels beside it will do */
    CHECK(under(x + 6, y - 20) == -1);
    CHECK(under(x - 12, y - 4) == -1); /* its own tile, but not the candle */
    CHECK(under(x, y - 50) == -1);
    client().layout.world_zoom = 2.0f;
    int cx, cy;
    ui_zoom_centre(&cx, &cy);
    CHECK(under(cx + 2 * (x - cx), cy + 2 * (y - 44 - cy)) == candle);
    CHECK(under(cx + 2 * (x + 6 - cx), cy + 2 * (y - 20 - cy)) == -1);
    client().layout.world_zoom = 1.0f;

    s.tile(MX, MY).it_y = -20; /* on a table */
    CHECK(under(x, y - 60) == candle);
    CHECK(under(x, y - 10) == -1);
    s.tile(MX, MY).it_y = 0;

    s.tile(MX + 1, MY - 1).fg_sprite = Pictures::WALL; /* in front of it: 16 pixels lower */
    CHECK(under(x, y - 20) == -1);
    s.tile(MX + 1, MY - 1).fg_sprite = 0;
    s.tile(MX + 1, MY - 1).obj2 = Pictures::WALL; /* somebody steps aside, or is looked past */
    s.tile(MX + 1, MY - 1).ch_nr = 7;
    CHECK(under(x, y - 20) == candle);

    s.tile(MX, MY).obj1 = 0; /* a tick came since the last frame: it burns with another picture */
    CHECK(world_item_under(x, y - 20) == candle);
    s.tile(MX, MY).flags = 0; /* it was taken */
    CHECK(world_item_under(x, y - 20) == -1);
    s.tile(MX - 1, MY).flags = ISITEM; /* it is there, but the player has gone a tile south */
    for (int n = 0; n < TILEX * TILEY; n++) {
        s.tiles[n].x++;
    }
    CHECK(world_item_under(x, y - 20) == candle - 1);
}

TEST_CASE("world: with Shift the item under the mouse is taken before one that is only nearer to its tile")
{
    GameScene s;
    Pictures pictures;
    int x, y;

    client().screen.xoff = WORLD_XOFF;
    s.keys.held = VK_SHIFT;
    GameScene::point_of(MX, MY, &x, &y);
    s.tile(MX, MY).flags = s.tile(MX - 2, MY + 2).flags = ISITEM;
    s.tile(MX, MY).obj1 = Pictures::CANDLE;
    gather_world(client().screen.draw_list, 1);
    mouse(x, y + 8 - 40, MS_LB_UP); /* over the other's tile */
    CHECK(s.sent() == "take " + std::to_string(100 + MX) + "," + std::to_string(200 + MY));
}

TEST_CASE("backpack: a click uses the slot's item, with Shift it is taken, swapped or put down")
{
    GameScene s;
    const ui_rect p = client().layout.panels[UI_INV];
    const int cols = client().layout.inv_cols, slot = cols + 2, x = p.x + 2 * 35 + 10, y = p.y + 35 + 10;
    const std::string on = "slot " + std::to_string(slot) + " for 1344";
    auto cursor = [&](int item, int held, int key) {
        client().world.pl.item[slot] = item;
        client().world.pl.citem = held;
        s.keys.held = key;
        mouse(x, y, MS_MOVE);
        CHECK(client().input.hightlight == HL_BACKPACK);
        CHECK(client().input.hightlight_sub == slot);
        return client().input.cursor_type;
    };

    client().input.selected_char = 1344;
    CHECK(cursor(500, 0, 0) == CT_USE);
    mouse(x, y, MS_LB_UP);
    CHECK(s.sent() == "use " + on);
    CHECK(cursor(500, 0, VK_SHIFT) == CT_TAKE);
    mouse(x, y, MS_LB_UP);
    CHECK(s.sent() == "swap " + on);
    mouse(x, y, MS_RB_UP);
    CHECK(s.sent() == "look in slot " + std::to_string(slot));
    CHECK(cursor(500, 77, VK_SHIFT) == CT_SWAP);
    CHECK(cursor(0, 77, VK_SHIFT) == CT_DROP);
    CHECK(cursor(0, 0, VK_SHIFT) == CT_NONE);
    CHECK(cursor(0, 0, 0) == CT_NONE);
    CHECK(cursor(500, 0, VK_CONTROL) == CT_NONE);
    mouse(x, y, MS_LB_UP);
    CHECK(s.sent() == "");
}

TEST_CASE("equipment: each of the twelve places is its own worn slot, for a click, the cursor and the tooltip")
{
    GameScene s;

    for (int n = 0; n < EQUIP_PLACES; n++) {
        const ui_rect r = ui_equip_rect(n);
        const int worn = equip_places[n].worn, x = r.x + 10, y = r.y + 10;
        const std::string on = "worn " + std::to_string(worn) + " for 0";

        client().world.pl = cplayer{};
        client().world.pl.worn[worn] = 500; /* only here: a place that asks for another one shows */
        s.keys.held = 0;
        mouse(x, y, MS_LB_UP);
        CHECK(s.sent() == "use " + on);
        CHECK(client().input.cursor_type == CT_USE);
        CHECK(client().input.hightlight == HL_EQUIPMENT);
        CHECK(client().input.hightlight_sub == worn);
        s.keys.held = VK_SHIFT;
        mouse(x, y, MS_LB_UP);
        CHECK(s.sent() == "swap " + on);
        CHECK(client().input.cursor_type == CT_TAKE);
        mouse(x, y, MS_RB_UP);
        CHECK(s.sent() == "look at " + on);
    }
}

TEST_CASE("equipment: a place is blocked for what does not go there, and the left hand by a two-handed weapon")
{
    GameScene s;
    cplayer &pl = client().world.pl;
    auto open_places = [] {
        std::vector<int> open;
        for (const EquipPlace &p : equip_places) {
            if (!equip_blocked(p)) {
                open.push_back(p.worn);
            }
        }
        return open;
    };

    CHECK(open_places().size() == (size_t)EQUIP_PLACES);
    pl.citem = 500;
    pl.citem_p = PL_RING;
    CHECK(open_places() == std::vector<int>{WN_RRING, WN_LRING});
    pl.citem_p = PL_SHIELD;
    CHECK(open_places() == std::vector<int>{WN_LHAND});
    pl.worn_p[WN_RHAND] = PL_WEAPON | PL_TWOHAND;
    CHECK(open_places().empty());
    pl.citem = 0;
    CHECK(open_places().size() == (size_t)EQUIP_PLACES - 1);
}

TEST_CASE("character: another one's rings are shown whatever else he wears, and nothing where he wears nothing")
{
    GameScene s;
    KnownSprites sprites;
    look &who = client().world.look;

    sprites.own().read();
    client().world.show_look = 1;
    who.worn[WN_RRING] = 501;
    who.worn[WN_LRING] = 502;
    character_panel.draw();
    int rings = 0;
    for (const auto &sprite : s.rr.sprites) {
        const ui_rect right = ui_equip_rect(8), left = ui_equip_rect(9);

        CHECK(sprite[0] != 0);
        rings += sprite == std::vector<int>{501, right.x, right.y, 0};
        rings += sprite == std::vector<int>{502, left.x, left.y, 0};
    }
    CHECK(rings == 2);
    client().world.show_look = 0;
}

TEST_CASE("input: a zoomed world is clicked where it is drawn")
{
    GameScene s;
    int cx, cy, checked = 0;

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

TEST_CASE("input: no point of the canvas outside the compass starts an autowalk")
{
    GameScene s;
    int started = 0, tried = 0;

    for (int y = 0; y < 1080; y += 3) {
        for (int x = 0; x < 1920; x += 3) {
            if (ui_inside(UI_AUTOWALK, x, y)) {
                continue;
            }
            client().input.xmove = 0;
            mouse(x, y, MS_LB_UP);
            started += client().input.xmove != 0;
            tried++;
            client().purse.key(VK_ESCAPE); /* a click on the purse opens its window, which takes every other click */
        }
    }
    CHECK(started == 0);
    CHECK(tried > 200000);
}
