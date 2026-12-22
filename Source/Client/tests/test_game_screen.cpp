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
 * What the keys, the typed characters and the wheel do while the game runs
 * (game/game_screen.cpp).
 */
#include "doctest.h"
#include "game_scene.h"

#include "app/screen.h"
#include "game/log_scroll.h"

namespace {

struct KeyScene : GameScene {
    GameScreen screen;
    void key(int vk)
    {
        screen.key_down(vk);
    }
    /* the wheel with the mouse in the middle of a panel */
    void wheel_over(int panel, int dir)
    {
        const ui_rect &p = client().layout.panels[panel];

        client().input.mx = p.x + p.w / 2;
        client().input.my = p.y + p.h / 2;
        screen.wheel(dir);
    }
};

} // namespace

TEST_CASE("keys: F1 to F3 set the speed, F4, F6 and F7 what is shown, with Shift they are the user buttons")
{
    KeyScene s;
    pdata &pd = client().settings.pdata;

    s.key(VK_F1);
    s.key(VK_F1 + 1);
    s.key(VK_F1 + 2);
    CHECK(s.sent() == "speed 2\nspeed 1\nspeed 0");
    pd.show_proz = pd.hide = pd.show_names = 0;
    s.key(VK_F1 + 3);
    CHECK(int(pd.show_proz) == 1);
    s.key(VK_F1 + 5);
    CHECK(int(pd.hide) == 1);
    s.key(VK_F1 + 6);
    CHECK(int(pd.show_names) == 1);
    s.key(VK_F1 + 3);
    CHECK(int(pd.show_proz) == 0);

    pd.xbutton[0].skill_nr = 7;
    s.keys.held = VK_SHIFT;
    s.key(VK_F1);
    CHECK(s.sent() == "skill 7 on 0");
    s.keys.held = VK_CONTROL;
    s.key(VK_F1);
    CHECK(s.sent() == "skill 7 on 0");
}

TEST_CASE("keys: F9 to F11 are the renderer's: a picture, the brightness, the numbers in the chat")
{
    KeyScene s;
    struct Asked : NullRenderer {
        std::string what;
        void savescreen(void) override
        {
            what += "picture ";
        }
        void cycle_gamma(void) override
        {
            what += "brightness ";
        }
        void log_stats(void) override
        {
            what += "numbers ";
        }
    } asked;
    app().renderer = &asked;

    s.key(VK_F1 + 8);
    s.key(VK_F1 + 9);
    client().net.ser_ver = 0x020e07;
    s.key(VK_F1 + 10);
    CHECK(asked.what == "picture brightness numbers ");
    CHECK(std::string(client().chat.logtext[1]) == "Server Version 2.14.07");
    app().renderer = &s.rr;
}

TEST_CASE("keys: F12 and the window's cross both ask to leave, twice before the server is told")
{
    KeyScene s;

    client().logout = Logout{};
    s.key(VK_F1 + 11);
    CHECK(s.sent() == "");
    s.screen.close_request();
    CHECK(s.sent() == "leave");
    client().logout = Logout{};
}

TEST_CASE("keys: Escape stops the character, the shop, the autowalk and the chat")
{
    KeyScene s;

    client().world.show_shop = 1;
    client().input.xmove = 3;
    s.screen.character(VK_RETURN);
    s.screen.character('h');
    REQUIRE(client().chat.chat_open);
    s.key(VK_ESCAPE);
    CHECK(s.sent() == "stop");
    CHECK(client().world.show_shop == 0);
    CHECK(client().screen.noshop == QSIZE * 12);
    CHECK(client().input.xmove == 0);
    CHECK(!client().chat.chat_open);
    CHECK(client().chat.in_len == 0);
}

TEST_CASE("keys: the purse's open window takes them all, Escape closes it and still stops the character")
{
    KeyScene s;
    const ui_rect &p = client().layout.panels[UI_PURSE];

    client().world.pl.gold = 50000;
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    REQUIRE(client().purse.active());
    s.screen.character('4');
    s.key(VK_F1);
    CHECK(s.sent() == "");
    CHECK(!client().chat.chat_open);
    s.screen.character(VK_RETURN); /* takes the money, opens no chat */
    CHECK(s.sent() == "take money 400");
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    s.key(VK_ESCAPE);
    CHECK(!client().purse.active());
    CHECK(s.sent() == "stop");
}

TEST_CASE("typing: Enter opens the chat, a closed Chat window too, and says the line; letters alone do nothing")
{
    KeyScene s;

    s.screen.character('x');
    CHECK(client().chat.in_len == 0);
    ui_set_closed(W_CHAT, true);
    s.screen.character(VK_RETURN);
    CHECK(client().chat.chat_open);
    CHECK(!client().layout.windows[W_CHAT].closed);
    s.screen.character('h');
    s.screen.character('o');
    s.key(VK_BACK);
    s.screen.character('i');
    s.screen.character(VK_RETURN);
    CHECK(s.sent() == "say hi");
    CHECK(!client().chat.chat_open);
}

TEST_CASE("keys: Page Up and Page Down turn half a page of the chat, to its ends and no further")
{
    KeyScene s;
    const int half = client().layout.log_lines / 2;

    for (int n = 0; n < client().layout.log_lines + half; n++) {
        client().chat.add("line", 1);
    }
    REQUIRE(log_scroll_max() == half);
    s.key(VK_NEXT);
    CHECK(client().chat.logstart == 0);
    s.key(VK_PRIOR);
    CHECK(client().chat.logstart == half);
    s.key(VK_PRIOR);
    CHECK(client().chat.logstart == half);
    s.key(VK_NEXT);
    CHECK(client().chat.logstart == 0);
}

TEST_CASE("wheel: it turns what lies under the mouse: the minimap, the backpack, the skills, the chat")
{
    KeyScene s;
    Layout &l = client().layout;

    l.map_iso_zoom = 7;
    s.wheel_over(UI_MINIMAP, 1);
    s.wheel_over(UI_MINIMAP, 1);
    CHECK(l.map_iso_zoom == 8);
    l.map_iso_zoom = 1;
    s.wheel_over(UI_MINIMAP, -1);
    CHECK(l.map_iso_zoom == 1);

    l.windows[W_BACKPACK].sized = true;
    l.inv_cols = 8;
    l.inv_rows = 2;
    ui_place_window(W_BACKPACK);
    s.wheel_over(UI_INV, -1);
    CHECK(client().screen.inv_pos == 8);
    s.wheel_over(UI_INV, 1);
    CHECK(client().screen.inv_pos == 0);

    l.skill_cap = 8;
    l.windows[W_STATS].sized = true;
    ui_fit_skills(30, 10);
    s.wheel_over(UI_STATS, -1);
    CHECK(client().screen.skill_pos > 0);

    for (int n = 0; n < l.log_lines + 10; n++) {
        client().chat.add("line", 1);
    }
    s.wheel_over(UI_LOG, 1);
    CHECK(client().chat.logstart == 3);
    s.wheel_over(UI_HOTKEYS, 1); /* nothing to turn there */
    CHECK(client().chat.logstart == 3);
    CHECK(l.world_zoom == 1.0f);
}

TEST_CASE("mouse: the last place it moved to is remembered, a press alone is not a move")
{
    KeyScene s;
    const int x = client().layout.world.w / 2, y = client().layout.world.h / 2;

    s.screen.mouse(x, y, MS_MOVE);
    CHECK(client().input.mx == x);
    CHECK(client().input.my == y);
    s.screen.mouse(x + 50, y, MS_LB_DOWN);
    CHECK(client().input.mx == x);
}
