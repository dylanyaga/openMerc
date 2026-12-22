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
#include "interface_doubles.h"
#include "null_platform.h"

#include <cmath>
#include <cstdint>

#include "platform/keys.h"
#include "game/equipment.h"
#include "game/mouse.h"
#include "game/panel_draw.h"
#include "game/purse.h"
#include "app/settings.h"
#include "game/world_copy.h"

/* what input.cpp calls in the rest of the client */
void cmd_exit(void)
{
    client().logout.request_exit();
}

namespace {

struct HeldPlatform : NullPlatform {
    int held = 0; /* one VK_ code */
    int key_down(int vk) override
    {
        return vk == held;
    }
};

/* an empty world whose tile (x, y) of the window lies at (100 + x, 200 + y) of the map, the default windows */
struct ClickScene {
    WithRenderer rr;
    WithSocket net;
    WithSound sound;
    HeldPlatform keys;
    Platform *old = app().platform;
    cmap *tiles;

    ClickScene()
    {
        static cmap map[TILEX * TILEY];

        tiles = map;
        app().platform = &keys;
        app().init_done = 1;
        client().settings = Settings{};
        client().world = WorldCopy{};
        client().chat = Chat{};
        client().screen = ScreenState{};
        client().input = InputState{};
        client().purse.key(VK_ESCAPE);
        client().autowalk.mouse(-1, -1, MS_MOVE);
        for (int n = 0; n < TILEX * TILEY; n++) {
            map[n] = cmap{};
            map[n].x = (unsigned short)(100 + n % TILEX);
            map[n].y = (unsigned short)(200 + n / TILEX);
        }
        client().world.map = map;
        modern();
    }
    ~ClickScene()
    {
        client().world.map = nullptr;
        app().platform = old;
    }
    cmap &tile(int x, int y)
    {
        return tiles[x + y * TILEX];
    }
    /* the canvas point in the middle of a tile's floor */
    static void point_of(int x, int y, int *cx, int *cy)
    {
        const Layout &l = client().layout;

        *cx = 16 * (x + y) + l.view_x - (TILEX - 34) / 2 * 32 + 32 - 176; /* (eng_display draws the world 176 left) */
        *cy = 8 * (x - y) + l.view_y - 8;
    }
    void click_tile(int x, int y, int state = MS_LB_UP)
    {
        int cx, cy;

        point_of(x, y, &cx, &cy);
        mouse(cx, cy, state);
        REQUIRE(ui_window_at(cx, cy) == -1);
    }
    /* the one command sent since the last call, "" for none: its name and its numbers */
    std::string sent()
    {
        std::string all;

        for (const auto &b : net.raw) {
            merc_Envelope e;
            REQUIRE(envelope_decode(b.data() + ENVELOPE_HEADER, b.size() - ENVELOPE_HEADER, e));
            auto place = [&](const char *name) {
                return std::string(name) + " " + std::to_string(e.body.move.x) + "," + std::to_string(e.body.move.y);
            };
            auto person = [&](const char *name) {
                return std::string(name) + " " + std::to_string(e.body.attack.cn);
            };
            switch (e.which_body) {
            case merc_Envelope_move_tag:
                all += place("move");
                break;
            case merc_Envelope_turn_tag:
                all += place("turn");
                break;
            case merc_Envelope_pickup_tag:
                all += place("take");
                break;
            case merc_Envelope_drop_tag:
                all += place("drop");
                break;
            case merc_Envelope_use_tag:
                all += place("use");
                break;
            case merc_Envelope_look_item_tag:
                all += place("look at");
                break;
            case merc_Envelope_attack_tag:
                all += person("attack");
                break;
            case merc_Envelope_give_tag:
                all += person("give");
                break;
            case merc_Envelope_look_tag:
                all += person("look");
                break;
            case merc_Envelope_inv_look_tag:
                all += "look in slot " + std::to_string(e.body.inv_look.slot);
                break;
            case merc_Envelope_inv_tag:
                switch ((InvAction)e.body.inv.action) {
                case InvAction::BackpackUse:
                    all += "use slot ";
                    break;
                case InvAction::BackpackSwap:
                    all += "swap slot ";
                    break;
                case InvAction::WornUse:
                    all += "use worn ";
                    break;
                case InvAction::WornSwap:
                    all += "swap worn ";
                    break;
                case InvAction::WornLook:
                    all += "look at worn ";
                    break;
                default:
                    all += "? ";
                }
                all += std::to_string(e.body.inv.slot) + " for " + std::to_string(e.body.inv.cn);
                break;
            default:
                all += "message " + std::to_string(e.which_body);
            }
        }
        net.raw.clear();
        return all;
    }
};

constexpr int MX = TILEX / 2, MY = TILEY / 2; /* the player's own tile */

} // namespace

TEST_CASE("world: a click walks to the tile, a right click turns that way, either ends the autowalk")
{
    ClickScene s;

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

TEST_CASE("world: Shift takes an item or uses it, a right click looks at it")
{
    ClickScene s;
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
    ClickScene s;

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
    ClickScene s;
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

TEST_CASE("world: Ctrl attacks the character near the point, or gives him what the player holds")
{
    ClickScene s;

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
    ClickScene s;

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

TEST_CASE("world: two keys at once mean nothing, and a god who builds needs none")
{
    ClickScene s;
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
    client().world.pl.citem = CITEM_BUILDING;
    s.click_tile(MX, MY);
    CHECK(s.sent() == "take " + there);
    s.click_tile(MX, MY, MS_RB_UP);
    CHECK(s.sent() == "drop " + there);
}

TEST_CASE("world: the tooltip finds the item under the mouse and the one drawn over the tile, not those further off")
{
    ClickScene s;
    int x, y;

    ClickScene::point_of(MX, MY, &x, &y);
    CHECK(world_item_under(x, y) == -1);
    s.tile(MX + 1, MY + 1).flags = ISITEM; /* a click would take this one */
    CHECK(world_item_under(x, y) == -1);
    s.tile(MX + 2, MY - 2).flags = ISITEM;
    CHECK(world_item_under(x, y) == (MX + 2) + (MY - 2) * TILEX);
    s.tile(MX, MY).flags = ISITEM;
    CHECK(world_item_under(x, y) == MX + MY * TILEX);
}

TEST_CASE("backpack: a click uses the slot's item, with Shift it is taken, swapped or put down")
{
    ClickScene s;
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
    ClickScene s;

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
    ClickScene s;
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
    ClickScene s;
    look &who = client().world.look;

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
    ClickScene s;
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
    ClickScene s;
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
