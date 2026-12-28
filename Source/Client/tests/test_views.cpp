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
 * What each window shows (the *_view.cpp files) and in which order a frame is
 * put together (frame_view.cpp, panel.cpp): on a renderer that keeps what it
 * was asked to draw.
 */
#include "doctest.h"
#include "game_scene.h"
#include "known_sprites.h"

#include <algorithm>

#include "game/equipment.h"
#include "game/panel_draw.h"
#include "game/windows.h"
#include "Common/ranks.h"

namespace {

using Sprite = std::vector<int>; /* number, x, y, effect */

bool has(const std::vector<Sprite> &all, const Sprite &one)
{
    return std::find(all.begin(), all.end(), one) != all.end();
}

std::string at(int panel, int dx, int dy, const std::string &font_and_text)
{
    const ui_rect &p = client().layout.panels[panel];

    return std::to_string(p.x + dx) + "," + std::to_string(p.y + dy) + "," + font_and_text;
}

constexpr int LIT = 16;

} // namespace

TEST_CASE("character window: what he has now and at most, his weapon, armour and experience")
{
    GameScene s;
    cplayer &pl = client().world.pl;

    pl.a_hp = 50, pl.hp[ST_TOTAL] = 120;
    pl.a_end = 7, pl.end[ST_TOTAL] = 80;
    pl.a_mana = 0, pl.mana[ST_TOTAL] = 15;
    pl.weapon = 33, pl.armor = 21, pl.points_tot = 123456;
    vitals_panel.draw();
    CHECK(s.rr.shows("Hitpoints          50 120"));
    CHECK(s.rr.shows("Endurance           7  80"));
    CHECK(s.rr.shows("Mana                0  15"));
    info_panel.draw();
    CHECK(s.rr.shows("Weapon value           33"));
    CHECK(s.rr.shows("Armor value            21"));
    CHECK(s.rr.shows("Experience         123456"));
}

TEST_CASE("character window: the load is shown only while there is some")
{
    GameScene s;

    load_panel.draw();
    CHECK(s.rr.texts.empty());
    client().world.load = 42;
    load_panel.draw();
    CHECK(s.rr.shows(" 42%"));
}

TEST_CASE("character window: the player with what he wears, his name, his rank and his portrait")
{
    GameScene s;
    KnownSprites sprites;
    cplayer &pl = client().world.pl;

    sprites.own().read();
    snprintf(pl.name, sizeof pl.name, "Hokuri");
    pl.worn[WN_HEAD] = 700;
    pl.worn[WN_FEET] = 701;
    pl.points_tot = 0;
    s.tile(TILEX / 2, TILEY / 2).obj2 = 5000;
    client().input.hightlight = HL_EQUIPMENT;
    client().input.hightlight_sub = WN_FEET;
    character_panel.draw();
    const ui_rect head = ui_equip_rect(0), feet = ui_equip_rect(EQUIP_PLACES - 1);
    CHECK(has(s.rr.sprites, {700, head.x, head.y, 0}));
    CHECK(has(s.rr.sprites, {701, feet.x, feet.y, LIT})); /* the one under the mouse */
    REQUIRE(s.rr.portraits.size() == 1);
    CHECK(s.rr.portraits[0][0] == 5000);
    CHECK(s.rr.shows("Hokuri"));
    CHECK(s.rr.shows(rank_name[0]));
    CHECK(s.rr.sprites.back()[0] == picture(Picture::first_rank)); /* the insignia of the lowest rank */

    client().world.names.told(77, "Joe", 9);
    client().input.selected_char = 77; /* the selected character's name stands at the top */
    s.rr.forget();
    character_panel.draw();
    CHECK(s.rr.shows("Joe"));

    pl.citem = 900; /* a helmet in the hand goes on the head only: the other places are crossed out */
    pl.citem_p = PL_HEAD;
    s.rr.forget();
    character_panel.draw();
    CHECK(!has(s.rr.sprites, {picture(Picture::blocked_place), head.x, head.y, 0}));
    CHECK(has(s.rr.sprites, {picture(Picture::blocked_place), feet.x, feet.y, 0}));
}

TEST_CASE("character window: the bars grow with the values, up to the end of the box")
{
    GameScene s;
    cplayer &pl = client().world.pl;
    const ui_char_geo &cg = client().layout.cg;
    const int widest = client().layout.panels[UI_CHAR].w - 2 * cg.bar_x;
    auto hp_bar = [&](int now, int most) {
        pl.a_hp = now;
        pl.hp[ST_TOTAL] = most;
        s.rr.forget();
        character_panel.draw();
        REQUIRE(s.rr.fills.size() == 6); /* the most and the current of three */
        return s.rr.fills[1][2];
    };

    CHECK(hp_bar(100, 100) == cg.bar_full);
    CHECK(hp_bar(50, 100) == cg.bar_full / 2);
    CHECK(hp_bar(0, 100) == 0);
    CHECK(hp_bar(1000, 100) == std::min(2 * cg.bar_full, widest));
    CHECK(hp_bar(5, 0) == 0); /* nothing known yet */
}

TEST_CASE("character window: in a shop the shopkeeper stands in the box, with his own rank")
{
    GameScene s;
    KnownSprites sprites;
    look &shop = client().world.shop;

    sprites.own(25).read();
    client().world.show_shop = 1;
    shop.sprite = 6000;
    shop.points = 2000000000;
    snprintf(shop.name, sizeof shop.name, "Jefferson");
    s.tile(TILEX / 2, TILEY / 2).obj2 = 5000;
    character_panel.draw();
    REQUIRE(s.rr.portraits.size() == 1); /* not the player's */
    CHECK(s.rr.portraits[0][0] == 6000);
    CHECK(s.rr.shows("Jefferson"));
    CHECK(s.rr.sprites.back()[0] == picture(Picture::first_rank, 20)); /* the highest insignia, whatever the points */
}

TEST_CASE("character window: an empty place has its name, one that is filled has none")
{
    GameScene s;

    client().world.pl.worn[WN_HEAD] = 700;
    ui_draw_window(W_CHAR);
    CHECK(!s.rr.shows("Head"));
    CHECK(s.rr.shows("Feet"));
    CHECK(s.rr.shows("Right")); /* the hands and rings are written in two lines */
    CHECK(s.rr.shows("Ring"));

    client().world.show_look = 1; /* looking at someone, it is his equipment that counts */
    client().world.look.worn[WN_FEET] = 1;
    s.rr.forget();
    ui_draw_window(W_CHAR);
    CHECK(s.rr.shows("Head"));
    CHECK(!s.rr.shows("Feet"));
}

TEST_CASE("backpack: shows the slots from the first line on, the one under the mouse lit, and where the list stands")
{
    GameScene s;
    Layout &l = client().layout;
    const ui_rect &p = l.panels[UI_INV];

    l.inv_cols = 4;
    l.inv_rows = 2;
    client().world.pl.item[0] = 500; /* above the first line shown */
    client().world.pl.item[4] = 501;
    client().world.pl.item[9] = 502;
    client().world.pl.item[12] = 503; /* below the last */
    client().screen.inv_pos = 4;
    client().input.hightlight = HL_BACKPACK;
    client().input.hightlight_sub = 9;
    inventory_panel.draw();
    CHECK(s.rr.sprites == std::vector<Sprite>{{501, p.x + 1, p.y + 2, 0}, {502, p.x + 36, p.y + 37, LIT}});
    l.inv_cols = 8;
    l.inv_rows = 5; /* all of it is shown: nothing to scroll */
    client().screen.inv_pos = 0;
    s.rr.forget();
    inventory_panel.draw();
    CHECK(s.rr.bars.empty());
}

TEST_CASE("backpack: its slider runs from arrow to arrow, and a window without room for one has none")
{
    GameScene s;
    Layout &l = client().layout;
    const ui_rect &p = l.panels[UI_INV];
    auto slider = [&](int rows, int first) {
        l.inv_cols = 4;
        l.inv_rows = rows;
        client().screen.inv_pos = (unsigned)first;
        s.rr.forget();
        inventory_panel.draw();
        return s.rr.bars.empty() ? -1 : s.rr.bars[0][1] - p.y;
    };

    CHECK(slider(4, 0) == 36);
    CHECK(slider(4, 12) > 36);
    CHECK(slider(4, UI_INV_SLOTS - 16) == 4 * UI_SLOT - 34 - 11);
    CHECK(slider(2, 0) == -1);
    CHECK(slider(2, 4) == -1); /* (it was drawn far outside the canvas) */
    CHECK(slider(1, 4) == -1);
}

TEST_CASE("backpack: its scroll bar has arrows where a click on them scrolls, and is there only when it is needed")
{
    GameScene s;
    Layout &l = client().layout;
    auto sized = [&](int cols, int rows) {
        l.windows[W_BACKPACK].sized = true;
        l.inv_cols = cols;
        l.inv_rows = rows;
        ui_place_window(W_BACKPACK);
        s.rr.forget();
        ui_draw_window(W_BACKPACK);
        return ui_backpack_bar();
    };
    auto drawn = [&](const ui_rect &b) {
        return has(s.rr.stones, {(int)Stone::Red, b.x, b.y, b.w, b.h});
    };

    CHECK(sized(8, 5).w == 0); /* all of it is shown */
    CHECK(sized(8, 1).w == 0);
    for (int rows : {2, 3, 4}) {
        const ui_rect bar = sized(8, rows);
        const UiWindow &w = l.windows[W_BACKPACK];

        CHECK(drawn(bar));
        CHECK(bar.x + bar.w <= w.x + w.w - 2); /* inside the window's own line */
        client().screen.inv_pos = 0;
        mouse_backpack_arrows(bar.x + 7, bar.y + bar.h - 5, MS_LB_UP);
        CHECK(client().screen.inv_pos == 8);
        mouse_backpack_arrows(bar.x + 7, bar.y + 5, MS_LB_UP);
        CHECK(client().screen.inv_pos == 0);
    }
}

TEST_CASE("shop: its things, the price of the one under the mouse and what the held one would bring")
{
    GameScene s;
    KnownSprites sprites;
    look &shop = client().world.shop;
    const ui_rect &p = client().layout.panels[UI_SHOP];

    sprites.own().read();
    shop.item[0] = 800;
    shop.item[9] = 801;
    shop.price[9] = 1234;
    shop_panel.draw();
    CHECK(s.rr.sprites.empty()); /* no shop is open */

    client().world.show_shop = 1;
    client().input.hightlight = HL_SHOP;
    client().input.hightlight_sub = 9;
    shop_panel.draw();
    CHECK(s.rr.sprites == std::vector<Sprite>{{picture(Picture::shop_window), p.x, p.y, 0},
                                              {800, p.x + 2, p.y + 2, 0},
                                              {801, p.x + 37, p.y + 37, LIT}});
    CHECK(s.rr.texts == std::vector<std::string>{at(UI_SHOP, 5, 289, "1 Sell: 12G 34S")});

    client().input.hightlight = 0;
    shop.pl_price = 250;
    s.rr.forget();
    shop_panel.draw();
    CHECK(s.rr.texts.empty()); /* nothing in the hand to sell */
    client().world.pl.citem = 900;
    shop_panel.draw();
    CHECK(s.rr.texts == std::vector<std::string>{at(UI_SHOP, 5, 299, "1 Buy:  2G 50S")});
}

TEST_CASE("shop: a click buys, a right click looks, the cross closes it for a while")
{
    GameScene s;
    const ui_rect &p = client().layout.panels[UI_SHOP];

    client().world.shop.nr = 9;
    CHECK(mouse_shop(p.x + 5, p.y + 5, MS_LB_UP) == 0); /* no shop is open */
    client().world.show_shop = 1;
    client().world.pl.citem = 900;
    CHECK(mouse_shop(p.x + 5, p.y + 5, MS_LB_UP) == 1);
    CHECK(s.sent() == "shop 9 slot 0");
    CHECK(client().input.cursor_type == CT_DROP); /* an empty cell takes what is held */
    client().world.shop.item[0] = 800;
    mouse_shop(p.x + 5, p.y + 5, MS_RB_UP);
    CHECK(s.sent() == "shop 9 slot " + std::to_string(MAXSHOP));
    CHECK(client().input.cursor_type == CT_TAKE);

    CHECK(mouse_shop(p.x + 285, p.y + 5, MS_LB_DOWN) == 1);
    CHECK(client().world.show_shop == 1); /* only the release closes it */
    mouse_shop(p.x + 285, p.y + 5, MS_LB_UP);
    CHECK(client().world.show_shop == 0);
    CHECK(client().screen.noshop > 0);
}

TEST_CASE("chat window: the newest line at the bottom, each in its own font")
{
    GameScene s;
    Chat &chat = client().chat;

    client().layout.log_lines = 3;
    for (const char *line : {"one", "two", "three", "four"}) {
        chat.add(line, line[0] == 'f' ? 2 : 1);
    }
    log_panel.draw();
    CHECK(s.rr.said(at(UI_LOG, 3, 24, "2 four")));
    CHECK(s.rr.said(at(UI_LOG, 3, 14, "1 three")));
    CHECK(s.rr.said(at(UI_LOG, 3, 4, "1 two")));
    CHECK(!s.rr.shows("one"));
    CHECK(s.rr.shows("Press Enter to chat"));

    chat.scroll(1);
    s.rr.forget();
    log_panel.draw();
    CHECK(s.rr.said(at(UI_LOG, 3, 4, "1 one")));
    CHECK(!s.rr.shows("four"));
}

TEST_CASE("chat window: a long line being typed moves along so that the caret stays in the window")
{
    GameScene s;
    Chat &chat = client().chat;
    const int y = client().layout.panels[UI_LOG].y + 9 + 10 * client().layout.log_lines;
    auto caret = [&] {
        s.rr.forget();
        log_panel.draw();
        REQUIRE(s.rr.glyphs.size() == 1);
        return s.rr.glyphs[0];
    };
    auto column = [&](int n) {
        return std::to_string(client().layout.panels[UI_LOG].x + 3 + 6 * n) + "," + std::to_string(y) + " \x7f";
    };

    client().layout.log_cols = 20;
    chat.open();
    CHECK(caret() == column(0));
    for (char c = 'a'; c <= 'z'; c++) {
        chat.type(c);
    }
    CHECK(caret() == column(16)); /* four short of the width */
    CHECK(s.rr.shows("klmnopqrstuvwxyz"));
    for (int n = 0; n < 20; n++) {
        chat.edit_key(VK_LEFT);
    }
    CHECK(caret() == column(5)); /* back at the sixth letter: five are left to see before it */
    CHECK(s.rr.shows("bcdefghijklmnopqrst"));
}

TEST_CASE("chat's scroll bar: its arrows, its track and the slider agree")
{
    GameScene s;
    Chat &chat = client().chat;
    const ui_rect &p = client().layout.panels[UI_LOGSCROLL];
    auto slider = [&] {
        s.rr.forget();
        log_scroll_panel.draw();
        return s.rr.bars.empty() ? -1 : s.rr.bars[0][1];
    };

    CHECK(slider() == -1); /* everything fits */
    CHECK(log_scroll_mouse(p.x + 5, p.y + 5, MS_LB_UP) == 0);
    for (int n = 0; n < client().layout.log_lines + 40; n++) {
        chat.add("line", 1);
    }
    REQUIRE(log_scroll_max() == 40);
    const int newest = slider();
    CHECK(newest == p.y + p.h - 42 - 11);

    CHECK(log_scroll_mouse(p.x + 5, p.y + 5, MS_LB_UP) == 1); /* the arrow up: back in time */
    CHECK(chat.logstart == 3);
    CHECK(slider() < newest);
    log_scroll_mouse(p.x + 5, p.y + p.h - 5, MS_LB_UP);
    CHECK(chat.logstart == 0);
    log_scroll_mouse(p.x + 5, p.y + 42, MS_LB_UP); /* the top of the track: the oldest line */
    CHECK(chat.logstart == 40);
    CHECK(slider() == p.y + 42);
    CHECK(log_scroll_mouse(p.x + 5, p.y + 60, MS_MOVE) == 1); /* moving over it does nothing */
    CHECK(chat.logstart == 40);
}

TEST_CASE("the Menu: what is on is framed in red: the open windows, the speed and what is hidden")
{
    GameScene s;
    pdata &pd = client().settings.pdata;
    auto lit = [&](const char *label) {
        s.rr.forget();
        menu_panel.draw();
        for (int i = 0; i < menu_button_count(); i++) {
            const MenuButton &m = menu_button(i);
            if (std::string(m.label) == label) {
                const ui_rect r = ui_menu_cell(m.col, m.row);
                CHECK(s.rr.shows(label));
                return has(s.rr.boxes, {r.x + 2, r.y + 2, r.w - 4, r.h - 4, (int)COL_RED});
            }
        }
        FAIL("no button " << label);
        return false;
    };

    client().world.pl.mode = 2;
    CHECK(lit("Fast"));
    CHECK(!lit("Slow"));
    client().world.pl.mode = 0;
    CHECK(lit("Slow"));
    for (const char *heading : {"Game Menus", "Character Speed", "Hide"}) {
        CHECK(s.rr.shows(heading));
    }
    pd.show_names = pd.show_proz = 1;
    pd.hide = client().settings.hide_trees = 0;
    for (const char *what : {"Walls", "Trees", "Names", "Health"}) {
        CHECK(!lit(what)); /* all is shown */
    }
    pd.show_names = 0;
    CHECK(lit("Names"));
    CHECK(!lit("Health"));
    pd.show_proz = 0;
    CHECK(lit("Health"));
    pd.hide = 1;
    CHECK(lit("Walls"));
    CHECK(!lit("Trees"));
    pd.hide = 0;
    client().settings.hide_trees = 1;
    CHECK(lit("Trees"));
    CHECK(!lit("Walls"));
    CHECK(lit("Chat"));
    ui_set_closed(W_CHAT, true);
    CHECK(!lit("Chat"));
    CHECK(!lit("Exit"));
}

TEST_CASE("hotkeys: each of the twelve has the name of its skill")
{
    GameScene s;

    for (int n = 0; n < UI_HOTKEY_COUNT; n++) {
        const std::string name = "K" + std::to_string(n);
        snprintf(client().settings.pdata.xbutton[n].name, sizeof(xbutton::name), "%s", name.c_str());
    }
    hotkeys_panel.draw();
    for (int n = 0; n < UI_HOTKEY_COUNT; n++) {
        const ui_rect r = ui_hotkey_rect(n);
        const std::string name = "K" + std::to_string(n);
        CHECK(s.rr.said(std::to_string(r.x + (r.w - 6 * (int)name.size()) / 2) + "," + std::to_string(r.y + 3) + ",1 " +
                        name));
    }
}

TEST_CASE("windows: the grip is drawn only on an unlocked window that can be sized, the cross on all but the Menu")
{
    GameScene s;
    Layout &l = client().layout;
    auto parts_in = [&](int id, const ui_rect &r) {
        int n = 0;
        s.rr.forget();
        draw_window_handles(id);
        for (const auto &f : s.rr.fills) {
            n += f[0] >= r.x && f[0] < r.x + r.w && f[1] >= r.y - 1 && f[1] < r.y + r.h;
        }
        return n;
    };

    CHECK(parts_in(W_CHAT, ui_grip_rect(W_CHAT)) == 0);
    l.windows[W_CHAT].locked = false;
    CHECK(parts_in(W_CHAT, ui_grip_rect(W_CHAT)) == 6);
    l.windows[W_CHAT].minimized = true;
    CHECK(parts_in(W_CHAT, ui_grip_rect(W_CHAT)) == 0);
    l.windows[W_CHAR].locked = false;
    REQUIRE(!ui_can_resize(W_CHAR));
    CHECK(parts_in(W_CHAR, ui_grip_rect(W_CHAR)) == 0);
    CHECK(parts_in(W_CHAT, ui_close_rect(W_CHAT)) == 8);

    /* the padlock: closed it has both sides of its shackle and a keyhole, open one side less */
    CHECK(parts_in(W_CHAT, ui_padlock_rect(W_CHAT)) == 4);
    l.windows[W_CHAT].locked = true;
    CHECK(parts_in(W_CHAT, ui_padlock_rect(W_CHAT)) == 5);
}

TEST_CASE("windows: a closed one is not drawn, a rolled-up one only its title, and the front one last")
{
    GameScene s;
    Layout &l = client().layout;
    auto place = [&](const char *title) {
        for (size_t n = 0; n < s.rr.styled.size(); n++) {
            if (s.rr.styled[n].text == title) {
                return (int)n;
            }
        }
        return -1;
    };
    const char *chat = ui_window_title(W_CHAT), *map = ui_window_title(W_MAP);

    draw_panels(1);
    CHECK(place(chat) >= 0);
    CHECK(place(map) >= 0);
    CHECK(s.rr.shows("Press Enter to chat"));
    CHECK(s.rr.shows("Hitpoints           0   0"));

    ui_raise(W_MAP);
    s.rr.forget();
    draw_panels(1);
    CHECK(place(chat) < place(map));
    ui_raise(W_CHAT);
    s.rr.forget();
    draw_panels(1);
    CHECK(place(map) < place(chat));

    l.windows[W_CHAT].minimized = true;
    l.windows[W_MAP].closed = true;
    s.rr.forget();
    draw_panels(1);
    CHECK(place(chat) >= 0);
    CHECK(!s.rr.shows("Press Enter to chat"));
    CHECK(place(map) == -1);

    l.windows[W_CHAT].minimized = false; /* before the game has started only the chat and the load are filled */
    s.rr.forget();
    draw_panels(0);
    CHECK(s.rr.shows("Press Enter to chat"));
    CHECK(!s.rr.shows("Hitpoints           0   0"));

    client().logout.do_exit = 1; /* and when it is over these, and of the Menu the way out */
    s.rr.forget();
    draw_panels(0);
    CHECK(s.rr.shows("Press Enter to chat"));
    CHECK(s.rr.shows("Exit"));
    CHECK(!s.rr.shows("Stats"));
    CHECK(!s.rr.shows("Game Menus"));
}

TEST_CASE("stats window: attributes, skills and spells have their titles, and a list too long for it a scroll bar")
{
    GameScene s;
    Layout &l = client().layout;
    auto draw = [&](int learned, int spells) {
        ui_fit_skills(learned, spells);
        s.rr.forget();
        ui_draw_window(W_STATS);
        const ui_rect &p = l.panels[UI_STATS];
        return has(s.rr.stones,
                   {(int)Stone::Red, p.x + UI_STATS_TABLE_W - 2, p.y + ui_row_top(8) - 2, 15, ui_stats_bar_h()});
    };

    CHECK(!draw(6, 2));
    CHECK(s.rr.shows("ATTRIBUTES       Base Mod"));
    CHECK(s.rr.shows("SKILLS           Base Mod"));
    CHECK(s.rr.shows("SPELLS           Base Mod"));
    CHECK(!draw(6, 0));
    CHECK(!s.rr.shows("SPELLS           Base Mod"));
    l.skill_cap = 5;
    CHECK(draw(30, 10));
}

TEST_CASE("frame: the stone, then the world, then the windows, then what the player holds, at the mouse")
{
    struct Order : RecRenderer {
        std::vector<std::string> steps;
        int visible = 1;
        int isvisible(void) override
        {
            return visible;
        }
        void step(const char *what)
        {
            if (steps.empty() || steps.back() != what) {
                steps.push_back(what);
            }
        }
        void stone_rect(Stone stone, int, int, int, int) override
        {
            step(stone == Stone::Navy && steps.empty() ? "background" : "windows");
        }
        void sprite(const WorldSprite &, Foot) override
        {
            step("world");
        }
        void icon(int nr, int x, int y, unsigned int effect, int) override
        {
            if (nr == 900) {
                step("hand");
                sprites.push_back({nr, x, y, (int)effect});
            }
        }
        void minimap(const Minimap &m, int, int, int, int) override
        {
            map = {m.x, m.y, m.zoom};
        }
        std::vector<int> map;
    } order;
    GameScene s;
    client().screen = ScreenState{};
    client().input.mx = client().layout.world.w / 2;
    client().input.my = client().layout.world.h / 2;
    client().world.pl.citem = 900;
    app().renderer = &order;

    order.visible = 0; /* minimized: nothing is worked out or drawn */
    draw_frame(true);
    CHECK(order.steps.empty());
    order.visible = 1;
    draw_frame(true);
    CHECK(order.steps == std::vector<std::string>{"background", "world", "windows", "hand"});
    CHECK(order.sprites == std::vector<Sprite>{{900, client().input.mx - 16, client().input.my - 16, 0}});
    CHECK(order.map == std::vector<int>{100 + TILEX / 2, 200 + TILEY / 2, 2}); /* the minimap, round the player */

    s.keys.held = VK_SHIFT; /* a click would put it down here: it is lit */
    order.sprites.clear();
    draw_frame(true);
    CHECK(order.sprites == std::vector<Sprite>{{900, client().input.mx - 16, client().input.my - 16, LIT}});

    order.steps.clear(); /* before the first tick there is no hand to show */
    draw_frame(false);
    CHECK(order.steps == std::vector<std::string>{"background", "world", "windows"});
    app().renderer = &s.rr;
}

TEST_CASE("frame: the player's own tile is marked on the minimap, and a selected character who is gone is let go")
{
    GameScene s;
    struct Visible : NullRenderer {
        int isvisible(void) override
        {
            return 1;
        }
    } visible;
    app().renderer = &visible;
    const size_t mine = (200 + TILEY / 2) + (100 + TILEX / 2) * 1024;

    client().world.xmap[mine] = 0;
    s.tile(30, 20).ch_nr = 77;
    client().input.selected_char = 77;
    draw_frame(true);
    CHECK(client().world.xmap[mine] == XMAP_PLAYER);
    CHECK(client().input.selected_char == 77);
    s.tile(30, 20).ch_nr = 0;
    client().world.show_shop = client().world.show_look = 1; /* a shop takes the place of the one looked at */
    draw_frame(true);
    CHECK(client().world.show_look == 0);
    CHECK(client().input.selected_char == 0);
    app().renderer = &s.rr;
}
