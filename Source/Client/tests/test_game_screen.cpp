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
 * (game/game_screen.cpp), and what the platform's events do
 * (app/events.cpp).
 */
#include "doctest.h"
#include "game_scene.h"

#include "app/screen.h"
#include "app/setup_screen.h"
#include "game/log_scroll.h"

#include <filesystem>
#include <unistd.h>

namespace fs = std::filesystem;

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

TEST_CASE("keys: there are twelve function keys, the thirteenth is none, with Shift neither")
{
    KeyScene s;

    s.keys.held = VK_SHIFT;
    client().layout.windows[W_STATS].closed = false;
    s.key(VK_F1 + 12); /* (the number after the user buttons is the Menu's first) */
    CHECK(!client().layout.windows[W_STATS].closed);
    CHECK(s.sent() == "");
}

TEST_CASE("keys: F9 writes the picture, F10 changes the brightness, F11 tells the versions")
{
    KeyScene s;
    struct Asked : NullRenderer {
        std::string what;
        void savescreen(void) override
        {
            what += "picture ";
        }
        float cycle_gamma(void) override
        {
            what += "brightness ";
            return 1.05f;
        }
    } asked;
    app().renderer = &asked;

    s.key(VK_F1 + 8);
    s.key(VK_F1 + 9);
    CHECK(std::string(client().chat.logtext[0]) == "Set gamma correction to 1.05");
    client().net.ser_ver = 0x020e07;
    s.key(VK_F1 + 10);
    CHECK(asked.what == "picture brightness ");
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

    for (int n = 0; n < UI_WINDOWS; n++) { /* over the world: closer and farther */
        l.windows[n].closed = true;
    }
    client().input.mx = l.world.x + l.world.w / 2;
    client().input.my = l.world.y + l.world.h / 2;
    const float zoom = l.world_zoom;
    s.screen.wheel(1);
    CHECK(l.world_zoom > zoom);
    s.screen.wheel(-1);
    CHECK(l.world_zoom == zoom);
    for (int n = 0; n < UI_WINDOWS; n++) {
        l.windows[n].closed = false;
    }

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

TEST_CASE("mouse: a moved window is written to layout.toml when it is let go, not on the way")
{
    KeyScene s;
    const fs::path old = fs::current_path(),
                   dir = fs::temp_directory_path() / ("merc-client-" + std::to_string(getpid()));
    bool on_the_way, at_the_end;

    client().layout.windows[W_HOTKEYS].locked = false;
    client().layout.dirty = false;
    fs::create_directory(dir);
    fs::current_path(dir);
    const ui_rect t = ui_title_rect(W_HOTKEYS);
    s.screen.mouse(t.x + 10, t.y + 5, MS_LB_DOWN);
    s.screen.mouse(t.x + 60, t.y + 55, MS_MOVE);
    on_the_way = fs::exists("layout.toml");
    s.screen.mouse(t.x + 60, t.y + 55, MS_LB_UP);
    at_the_end = fs::exists("layout.toml");
    fs::current_path(old);
    fs::remove_all(dir);
    CHECK(!on_the_way);
    CHECK(at_the_end);
    CHECK(!client().layout.dirty);
}

TEST_CASE("mouse: an open purse window takes the clicks from what lies under it")
{
    KeyScene s;
    const ui_rect &p = client().layout.panels[UI_PURSE], &d = client().layout.panels[UI_DIALOG];

    client().world.pl.gold = 50000;
    client().world.pl.item[0] = 500;
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    const ui_rect &inv = client().layout.panels[UI_INV];
    s.screen.mouse(inv.x + 5, inv.y + 5, MS_LB_UP);
    CHECK(s.sent() == "");
    CHECK(client().purse.active());
    const PursePart &cancel = Purse::parts[Purse::B_CANCEL];
    s.screen.mouse(d.x + cancel.x + 5, d.y + cancel.y + 5, MS_LB_UP);
    CHECK(!client().purse.active());
}

TEST_CASE("events: they go to the setup screen while it is shown, then to the game's")
{
    KeyScene s;

    CHECK(&current_screen() == &app().game_screen);
    game_char(VK_RETURN);
    CHECK(client().chat.chat_open);
    game_key_down(VK_ESCAPE);
    CHECK(!client().chat.chat_open);
    CHECK(s.sent() == "stop");
    game_mouse(33, 44, MS_MOVE);
    CHECK(client().input.mx == 33);
    const float before = client().layout.world_zoom;
    game_mouse(client().layout.world.w / 2, client().layout.world.h / 2, MS_MOVE);
    game_mouse_wheel(1);
    CHECK(client().layout.world_zoom >= before);
    client().layout.world_zoom = 1.0f;
    client().logout = Logout{};
    game_close_request();
    CHECK(client().logout.firstquit == 1);
    client().logout = Logout{};
}

TEST_CASE("events: the window's size sets the canvas and the layout, once the game has started")
{
    GameScene s;
    struct Sized : NullRenderer {
        int w = 800, h = 600, asked = 0, answer = 0;
        int width(void) override
        {
            return w;
        }
        int height(void) override
        {
            return h;
        }
        int resize(int nw, int nh, int) override
        {
            asked++;
            if (answer == 0) {
                w = nw;
                h = nh;
            }
            return answer;
        }
    } canvas;
    struct Window : NullPlatform {
        int w = 3840, h = 2160, least = 0;
        void window_pixels(int *pw, int *ph) override
        {
            *pw = w;
            *ph = h;
        }
        void window_min_size(int mw, int) override
        {
            least = mw;
        }
    } window;
    app().renderer = &canvas;
    app().platform = &window;
    client().screen.inv_pos = client().screen.skill_pos = 8;

    app().game_started = 0;
    game_window_resized();
    CHECK(canvas.asked == 0);
    app().game_started = 1;
    game_window_resized();
    CHECK(canvas.w == 1920); /* shown twice as large */
    CHECK(client().layout.canvas_w == 1920);
    CHECK(client().layout.canvas_h == 1080);
    CHECK(client().screen.inv_pos == 0);
    CHECK(client().screen.skill_pos == 0);
    CHECK(window.least == UI_MIN_W);
    game_window_resized(); /* nothing new */
    CHECK(canvas.asked == 1);

    window.w = 1366, window.h = 768;
    canvas.answer = -1; /* the renderer cannot: the layout stays with the canvas there is */
    game_window_resized();
    CHECK(canvas.asked == 2);
    CHECK(client().layout.canvas_w == 1920);
    app().game_started = 0;
}
