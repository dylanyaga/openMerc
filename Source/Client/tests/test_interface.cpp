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
 * Client unit tests for the interface's panels (layout.cpp, panels.cpp,
 * purse.cpp, linked as they are): where each panel sits and takes clicks, the
 * purse's window, the spell timer and the autowalk compass. The renderer
 * records what is drawn; the socket records what the client sends.
 */
#include "doctest.h"
#include "interface_doubles.h"
#include "temp_folder.h"
#include "game/equipment.h"
#include "game/mouse.h"
#include "game/windows.h"
#include "app/window_store.h"
#include <unistd.h>

TEST_CASE("layout: the canvas for a window keeps whole-number scales")
{
    int w, h;

    ui_canvas_for_window(1920, 1080, &w, &h);
    CHECK(w == 1920);
    CHECK(h == 1080);
    ui_canvas_for_window(3840, 2160, &w, &h); /* 2x */
    CHECK(w == 1920);
    CHECK(h == 1080);
    ui_canvas_for_window(1024, 768, &w, &h);
    CHECK(w == 1024);
    CHECK(h == 768);
    ui_canvas_for_window(800, 600, &w, &h); /* smaller than the minimum: the minimum */
    CHECK(w == UI_MIN_W);
    CHECK(h == UI_MIN_H);
    ui_canvas_for_window(2100, 1600, &w, &h); /* the scale rounds to 1: no halving */
    CHECK(w == 2100);
    CHECK(h == 1600);
    ui_canvas_for_window(1900, 2000, &w, &h); /* half would be too narrow */
    CHECK(w == 1900);
    CHECK(h == 2000);
    ui_canvas_for_window(2400, 1500, &w, &h);
    CHECK(w == 2400);
    CHECK(h == 1500);
}

TEST_CASE("layout: ui_inside takes the top left edge in and the bottom right edge out")
{
    client().layout = Layout{};
    client().layout.panels[UI_INV] = {10, 20, 30, 40};
    CHECK(ui_inside(UI_INV, 10, 20));
    CHECK(ui_inside(UI_INV, 39, 59));
    CHECK(!ui_inside(UI_INV, 9, 20));
    CHECK(!ui_inside(UI_INV, 10, 19));
    CHECK(!ui_inside(UI_INV, 40, 59));
    CHECK(!ui_inside(UI_INV, 39, 60));
}

TEST_CASE("layout: over a panel means over a window or a panel, not the bare world")
{
    modern();
    const struct ui_rect &w = client().layout.world;
    CHECK(w.x == 0);
    CHECK(w.w == 1920);
    CHECK(!ui_over_panel(w.w / 2, w.h / 2)); /* the middle of the world */
    CHECK(ui_over_panel(client().layout.windows[W_STATS].x + 3, client().layout.windows[W_STATS].y + 3)); /* a title */
    CHECK(ui_over_panel(-1, 5)); /* outside the canvas */
    /* a panel inside the area counts, the shop and the purse's window do not */
    client().layout.panels[UI_SHOP] = {w.w / 2, w.h / 2, 50, 50};
    CHECK(!ui_over_panel(w.w / 2 + 5, w.h / 2 + 5));
    client().layout.panels[UI_INV] = {w.w / 2 + 100, w.h / 2 + 100, 50, 50};
    CHECK(ui_over_panel(w.w / 2 + 100, w.h / 2 + 100));
    CHECK(!ui_over_panel(w.w / 2 + 99, w.h / 2 + 100));
}

TEST_CASE("windows: the default places are inside the canvas and a window holds its panels")
{
    for (auto size : {std::pair<int, int>{1920, 1080}, {1366, 768}, {1024, 768}}) {
        modern(size.first, size.second);
        const Layout &l = client().layout;
        for (int n = 0; n < UI_WINDOWS; n++) {
            const UiWindow &w = l.windows[n];
            CHECK(w.x >= 0);
            CHECK(w.y >= 0);
            CHECK(w.x + w.w <= size.first);
            CHECK(w.y + w.h <= size.second);
            CHECK(w.locked);
        }
        for (int p = 0; p < UI_PANELS; p++) {
            int id = ui_window_of(p);
            const ui_rect &r = l.panels[p];
            if (id < 0 || !r.w || p == UI_HOTKEYS) { /* the buttons' rect reaches 2 pixels past its picture */
                continue;
            }
            const UiWindow &w = l.windows[id];
            CHECK(r.x >= w.x);
            CHECK(r.y >= w.y);
            CHECK(r.x + r.w <= w.x + w.w);
            CHECK(r.y + r.h <= w.y + w.h);
        }
    }
}

TEST_CASE("windows: a locked window stays, an unlocked one follows its title bar, the padlock toggles")
{
    modern();
    Layout &l = client().layout;
    ui_rect t = ui_title_rect(W_HOTKEYS);
    int x0 = l.windows[W_HOTKEYS].x, y0 = l.windows[W_HOTKEYS].y, bx = l.panels[UI_HOTKEYS].x;

    CHECK(windows_mouse(t.x + 10, t.y + 5, MS_LB_DOWN)); /* locked: only raised */
    CHECK(windows_mouse(t.x + 60, t.y + 50, MS_MOVE) == 0);
    CHECK(l.windows[W_HOTKEYS].x == x0);
    CHECK(l.stack[UI_WINDOWS - 1] == W_HOTKEYS);

    ui_rect lock = ui_padlock_rect(W_HOTKEYS);
    CHECK(windows_mouse(lock.x + 2, lock.y + 2, MS_LB_DOWN));
    CHECK(!l.windows[W_HOTKEYS].locked);
    windows_mouse(lock.x + 2, lock.y + 2, MS_LB_UP);

    CHECK(windows_mouse(t.x + 10, t.y + 5, MS_LB_DOWN));
    CHECK(windows_mouse(t.x + 10 - 40, t.y + 5 - 30, MS_MOVE));
    CHECK(windows_mouse(t.x + 10 - 40, t.y + 5 - 30, MS_LB_UP));
    CHECK(l.windows[W_HOTKEYS].x == x0 - 40);
    CHECK(l.windows[W_HOTKEYS].y == y0 - 30);
    CHECK(l.panels[UI_HOTKEYS].x == bx - 40); /* the members went along */
    CHECK(l.windows[W_HOTKEYS].moved);
    CHECK(l.dirty);

    /* it keeps its distance to the corner when the canvas changes */
    int right = 1920 - (l.windows[W_HOTKEYS].x + l.windows[W_HOTKEYS].w);
    layout_modern(1366, 768);
    CHECK(1366 - (l.windows[W_HOTKEYS].x + l.windows[W_HOTKEYS].w) == right);

    /* a right click on the padlock puts it back */
    lock = ui_padlock_rect(W_HOTKEYS);
    windows_mouse(lock.x + 2, lock.y + 2, MS_RB_DOWN);
    CHECK(!l.windows[W_HOTKEYS].moved);
    CHECK(l.windows[W_HOTKEYS].x == 1366 - 330 - l.windows[W_HOTKEYS].w - 6); /* above the chat's right end */
}

TEST_CASE("layout: the world's diamond is centred on the canvas both ways")
{
    for (auto size : {std::pair<int, int>{1920, 1080}, {1366, 768}, {1024, 768}}) {
        modern(size.first, size.second);
        const Layout &l = client().layout;
        int cx, cy;

        ui_zoom_centre(&cx, &cy); /* the player's tile, the diamond's middle */
        CHECK(cx == size.first / 2);
        CHECK(cy == size.second / 2);
        CHECK(l.view_y - 8 == size.second / 2);
    }
}

TEST_CASE("windows: the minimize button rolls a window up to its title bar and back")
{
    for (int id = 0; id < UI_WINDOWS; id++) {
        modern();
        ui_set_closed(id, false); /* the quest log starts closed */
        Layout &l = client().layout;
        const int x = l.windows[id].x, y = l.windows[id].y, w = l.windows[id].w, h = l.windows[id].h;
        ui_rect b = ui_minimize_rect(id);
        ui_rect lock = ui_padlock_rect(id);

        CHECK(b.x + b.w <= lock.x); /* beside the padlock, not over it */
        CHECK(b.x >= x);
        CHECK(windows_mouse(b.x + 2, b.y + 2, MS_LB_DOWN));
        CHECK(l.windows[id].minimized);
        CHECK(l.windows[id].h == UI_TITLE_H);
        CHECK(l.windows[id].y == y);
        CHECK(l.windows[id].x == x);
        CHECK(l.windows[id].w == w);
        for (int p = 0; p < UI_PANELS; p++) {
            if (ui_window_of(p) == id) {
                CHECK(l.panels[p].w == 0);
            }
        }
        CHECK(l.dirty);
        if (id != W_CHAT) { /* the body's place no longer belongs to the window (the chat's lies under none either) */
            CHECK(ui_window_at(x + 3, y + UI_TITLE_H + 3) != id);
        }
        CHECK(ui_window_at(x + 3, y + 3) == id);

        CHECK(windows_mouse(b.x + 2, b.y + 2, MS_LB_DOWN)); /* the same place: the button stays */
        CHECK(!l.windows[id].minimized);
        CHECK(l.windows[id].h == h);
        CHECK(l.windows[id].y == y);
    }
}

TEST_CASE("windows: a right click on the padlock opens a minimized window again")
{
    modern();
    Layout &l = client().layout;
    ui_rect b = ui_minimize_rect(W_HOTKEYS);

    windows_mouse(b.x + 2, b.y + 2, MS_LB_DOWN);
    CHECK(l.windows[W_HOTKEYS].minimized);
    ui_rect lock = ui_padlock_rect(W_HOTKEYS);
    windows_mouse(lock.x + 2, lock.y + 2, MS_RB_DOWN);
    CHECK(!l.windows[W_HOTKEYS].minimized);
}

TEST_CASE("windows: the close button hides a window, keeps its place and size, and the Menu has none")
{
    for (int id = 0; id < UI_WINDOWS; id++) {
        modern();
        ui_set_closed(id, false); /* the quest log starts closed */
        Layout &l = client().layout;
        const UiWindow before = l.windows[id];
        const ui_rect lock = ui_padlock_rect(id), mini = ui_minimize_rect(id), close = ui_close_rect(id);

        if (id == W_MENU) {
            CHECK(!ui_can_close(id));
            CHECK(mini.x + mini.w <= lock.x); /* the minimize button takes the close button's place */
            CHECK(windows_mouse(mini.x + 2, mini.y + 2, MS_LB_DOWN));
            CHECK(!l.windows[id].closed);
            ui_set_closed(id, true); /* refused */
            CHECK(!l.windows[id].closed);
            continue;
        }
        CHECK(ui_can_close(id));
        CHECK(mini.x + mini.w <= close.x);
        CHECK(close.x + close.w <= lock.x);
        CHECK(windows_mouse(close.x + 2, close.y + 2, MS_LB_DOWN));
        CHECK(l.windows[id].closed);
        CHECK(l.dirty);
        CHECK(l.windows[id].x == before.x);
        CHECK(l.windows[id].y == before.y);
        CHECK(l.windows[id].w == before.w);
        CHECK(l.windows[id].h == before.h);
        for (int p = 0; p < UI_PANELS; p++) {
            if (ui_window_of(p) == id) {
                CHECK(l.panels[p].w == 0);
            }
        }
        CHECK(ui_window_at(before.x + 3, before.y + 3) != id);
    }
}

TEST_CASE("windows: the Menu's buttons close and reopen every other window, keeping a rolled-up one rolled up")
{
    modern();
    Layout &l = client().layout;

    for (int id = 0; id < UI_WINDOWS - 1; id++) {
        const ui_rect r = ui_menu_button_rect(id);
        const int cx = r.x + r.w / 2, cy = r.y + r.h / 2;

        CHECK(r.x >= l.panels[UI_MENU].x);
        CHECK(r.x + r.w <= l.panels[UI_MENU].x + l.panels[UI_MENU].w);
        CHECK(r.y + r.h <= l.panels[UI_MENU].y + l.panels[UI_MENU].h);
        for (int other = 0; other < id; other++) {
            const ui_rect o = ui_menu_button_rect(other);
            const bool apart = o.x + o.w <= r.x || r.x + r.w <= o.x || o.y + o.h <= r.y || r.y + r.h <= o.y;
            CHECK(apart);
        }
        l.windows[id].minimized = (id % 2) == 1;
        ui_set_closed(id, false); /* the quest log starts closed */
        ui_place_window(id);
        CHECK(mouse_menu(cx, cy, MS_LB_UP));
        CHECK(l.windows[id].closed);
        CHECK(l.windows[id].minimized == ((id % 2) == 1));
        CHECK(mouse_menu(cx, cy, MS_LB_UP));
        CHECK(!l.windows[id].closed);
        CHECK(l.windows[id].minimized == ((id % 2) == 1));
        CHECK(l.stack[UI_WINDOWS - 1] == id); /* reopened: in front */
        CHECK(l.windows[id].moved);           /* and it keeps this place from now on */
    }
    CHECK(!mouse_menu(l.panels[UI_MENU].x - 3, l.panels[UI_MENU].y - 3,
                      MS_LB_UP)); /* beside the buttons: not the Menu's */
}

TEST_CASE("windows: the hotkeys flow into as many columns as the window is wide")
{
    modern();
    Layout &l = client().layout;

    for (int want = 40; want <= 700; want += 7) {
        const int cols = max(1, min(UI_HOTKEY_COUNT, (want - 7) / UI_HOTKEY_W));
        const UiWindow &w = l.windows[W_HOTKEYS];

        ui_resize_to(W_HOTKEYS, want, 100);
        CHECK(l.hotkey_cols == cols);
        CHECK(w.sized);
        const ui_rect &p = l.panels[UI_HOTKEYS];
        CHECK(p.x >= w.x);
        CHECK(p.x + p.w <= w.x + w.w);
        CHECK(p.y + p.h <= w.y + w.h);
        CHECK(p.w == w.w); /* the button area is as wide as the title bar */
        CHECK(p.h == ((UI_HOTKEY_COUNT + cols - 1) / cols) * UI_HOTKEY_H + 6);
        const ui_rect first = ui_hotkey_rect(0), last = ui_hotkey_rect(cols - 1);
        CHECK(first.x - p.x == p.x + p.w - (last.x + last.w)); /* the same stone either side of the slots */
        CHECK(first.x - p.x >= 6);                             /* at least a border and the gap between two slots */
        for (int n = 0; n < UI_HOTKEY_COUNT; n++) {
            const ui_rect r = ui_hotkey_rect(n);

            CHECK(r.x >= p.x);
            CHECK(r.y >= p.y);
            CHECK(r.x + r.w <= p.x + p.w);
            CHECK(r.y + r.h <= p.y + p.h);
            CHECK(ui_hotkey_at(r.x + 1, r.y + 1) == n);
            CHECK(ui_hotkey_at(r.x + r.w - 1, r.y + r.h - 1) == n);
            CHECK(mouse_hotkeys(r.x + 3, r.y + 3, MS_MOVE) == 1);
        }
        CHECK(ui_hotkey_at(p.x - 1, p.y - 1) == -1);
    }
    ui_resize_to(W_HOTKEYS, 10000, 100); /* one row */
    CHECK(l.hotkey_cols == UI_HOTKEY_COUNT);
    CHECK(l.panels[UI_HOTKEYS].h == UI_HOTKEY_H + 6);
    ui_resize_to(W_HOTKEYS, 1, 100); /* a stack */
    CHECK(l.hotkey_cols == 1);
    CHECK(l.panels[UI_HOTKEYS].h == UI_HOTKEY_COUNT * UI_HOTKEY_H + 6);
}

TEST_CASE("windows: layout.toml keeps the places, units, locks and stacking; a damaged file means the defaults")
{
    const TempFolder folder;

    modern();
    Layout &l = client().layout;
    l.windows[W_CHAT].locked = false;
    ui_resize_to(W_CHAT, 900, 300);
    l.windows[W_CHAT].x = 400;
    l.windows[W_CHAT].y = 600;
    ui_anchor(W_CHAT);
    ui_raise(W_STATS);
    l.windows[W_MAP].locked = false;
    ui_resize_to(W_BACKPACK, 400, 300);
    l.windows[W_SPELLS].minimized = true;
    l.windows[W_CHAR].closed = true;
    l.windows[W_MENU].closed = true; /* the Menu never closes */
    ui_resize_to(W_HOTKEYS, 7 * UI_HOTKEY_W + 7, 100);
    save_windows();

    Layout saved = l;
    client().layout = Layout{};
    load_windows();
    layout_modern(1920, 1080);
    CHECK(l.windows[W_CHAT].x == 400);
    CHECK(l.windows[W_CHAT].y == 600);
    CHECK(l.windows[W_CHAT].w == saved.windows[W_CHAT].w);
    CHECK(l.log_lines == saved.log_lines);
    CHECK(!l.windows[W_CHAT].locked);
    CHECK(!l.windows[W_MAP].locked);
    CHECK(l.windows[W_STATS].locked);
    CHECK(l.windows[W_SPELLS].minimized);
    CHECK(l.windows[W_SPELLS].h == UI_TITLE_H);
    CHECK(!l.windows[W_CHAT].minimized);
    CHECK(l.windows[W_CHAR].closed);
    CHECK(l.panels[UI_WORN].w == 0);
    CHECK(!l.windows[W_SPELLS].closed);
    CHECK(!l.windows[W_MENU].closed);
    CHECK(l.hotkey_cols == 7);
    CHECK(l.inv_cols == saved.inv_cols);
    CHECK(l.inv_rows == saved.inv_rows);
    CHECK(l.stack[UI_WINDOWS - 1] == W_STATS);
    for (int n = 0; n < UI_WINDOWS; n++) {
        CHECK(l.stack[n] == saved.stack[n]);
    }

    /* a file from before the minimize column: nine numbers, every window open */
    FILE *old9 = fopen("layout.toml", "wb");
    REQUIRE(old9 != nullptr);
    fputs("windows = [[\"spells\", 0, 0, 0, 0, 0, 0, 0, 1]]\n", old9);
    fclose(old9);
    client().layout = Layout{};
    load_windows();
    layout_modern(1920, 1080);
    CHECK(!l.windows[W_SPELLS].minimized);
    CHECK(!l.windows[W_SPELLS].closed);
    CHECK(l.hotkey_cols == 4);

    /* a file from before the closed column: ten numbers, every window shown */
    old9 = fopen("layout.toml", "wb");
    REQUIRE(old9 != nullptr);
    fputs("windows = [[\"spells\", 0, 0, 0, 0, 0, 0, 0, 1, 1], [\"hotkeys\", 0, 0, 0, 0, 1, 0, 0, 1, 0]]\n", old9);
    fclose(old9);
    client().layout = Layout{};
    load_windows();
    layout_modern(1920, 1080);
    CHECK(l.windows[W_SPELLS].minimized);
    CHECK(!l.windows[W_SPELLS].closed);
    CHECK(l.windows[W_QUESTS].closed); /* a window the file has never heard of starts as it does without one */
    CHECK(l.hotkey_cols == 4);         /* a stored 0 means the default */

    /* a damaged file, and a row for a window nobody knows */
    FILE *f = fopen("layout.toml", "wb");
    REQUIRE(f != nullptr);
    fputs("windows = [[\"nowhere\", 1, 1, 1, 1, 1, 1, 1, 1], [\"chat\", 1]]\n", f);
    fclose(f);
    client().layout = Layout{};
    load_windows();
    layout_modern(1920, 1080);
    CHECK(!l.windows[W_CHAT].moved);
    f = fopen("layout.toml", "wb");
    fputs("windows = [[", f);
    fclose(f);
    client().layout = Layout{};
    load_windows();
    layout_modern(1920, 1080);
    CHECK(!l.windows[W_CHAT].moved);

    remove("layout.toml");
}

TEST_CASE("windows: the grips change the chat's size, the backpack's slots, the minimap and the skill rows")
{
    modern();
    Layout &l = client().layout;
    int lines = l.log_lines, w0 = l.windows[W_CHAT].w;

    ui_resize_to(W_CHAT, w0 - 100, l.windows[W_CHAT].h + 50);
    CHECK(l.windows[W_CHAT].w == w0 - 100);
    CHECK(l.log_lines == lines + 5);
    CHECK(l.log_cols == (w0 - 100 - 8 - 17) / 6);
    CHECK(l.panels[UI_LOGSCROLL].x == l.panels[UI_LOG].x + l.panels[UI_LOG].w - 17);

    ui_resize_to(W_BACKPACK, 0, 0); /* as small as it goes */
    CHECK(l.inv_cols == 4);
    CHECK(l.inv_rows == 1);
    ui_resize_to(W_BACKPACK, 10000, 10000);
    CHECK(l.inv_cols * l.inv_rows <= UI_INV_SLOTS);
    CHECK(l.inv_cols >= 4);

    ui_resize_to(W_MAP, 400 + 8, 0);
    CHECK(l.map_size == 384);
    CHECK(l.panels[UI_AUTOWALK].w == 384);
    CHECK(ui_walk_square(1).x == 384 - 48);
    ui_resize_to(W_MAP, 100, 0);
    CHECK(l.map_size == 128);

    int cap = l.skill_cap;
    ui_resize_to(W_STATS, 0, 300);
    CHECK(l.skill_cap < cap);
    CHECK(l.skill_cap >= 3);
}

TEST_CASE("layout: the skill list is as wide as its scroll bar needs")
{
    modern();
    Layout &l = client().layout;
    int cap = l.skill_cap;
    REQUIRE(cap > 5);
    ui_fit_skills(cap, 0);
    CHECK(l.panels[UI_STATS].w == 207 + 55 + 36);
    ui_fit_skills(cap + 1, 0);
    CHECK(l.skill_rows == cap);
    CHECK(l.panels[UI_STATS].w == 207 + 55 + 36 + 13);
    ui_fit_skills(3, 1);
    CHECK(l.skills_learned == 2);
    CHECK(l.skill_rows == 3);
    CHECK(l.panels[UI_STATS].h == ui_row_top(11) + 14);
}

namespace {
struct StyleRecorder : NullRenderer {
    std::vector<std::vector<int>> glyphs; /* x, y, font, char, colour, scale, alpha */
    void styled_char(int x, int y, int font, int c, const TextStyle &st) override
    {
        glyphs.push_back({x, y, font, c, (int)st.color, st.scale, st.alpha});
    }
};
} // namespace

TEST_CASE("text style: a line steps by the glyph width times the scale, and the default is the font's own look")
{
    StyleRecorder r;
    TextStyle plain, big;

    big.color = rgb(10, 20, 30);
    big.scale = 3;
    big.alpha = 100;
    r.styled_text(5, 7, 1, plain, "ab");
    r.styled_text(50, 60, 2, big, "4.z");
    REQUIRE(r.glyphs.size() == 5);
    CHECK(r.glyphs[0] == std::vector<int>{5, 7, 1, 'a', (int)COL_FONT, 1, 255});
    CHECK(r.glyphs[1][0] == 11);
    CHECK(r.glyphs[2] == std::vector<int>{50, 60, 2, '4', (int)rgb(10, 20, 30), 3, 100});
    CHECK(r.glyphs[3][0] == 68); /* 50 + 6 * 3 */
    CHECK(r.glyphs[4][0] == 86);
    CHECK(r.glyphs[4][3] == 'z');
    TextStyle zero;
    zero.scale = 0; /* never a zero step: the glyphs would pile up */
    r.glyphs.clear();
    r.styled_text(0, 0, 1, zero, "ab");
    CHECK(r.glyphs[1][0] == 6);
}

TEST_CASE("layout: the skill list's scroll bar is as tall as its tables, at every height")
{
    modern();
    Layout &l = client().layout;

    for (int rows = 4; rows <= 20; rows++) {
        ui_fit_skills(rows + 3, 3);
        l.skill_rows = rows;
        ui_place_window(W_STATS);
        int h = ui_stats_bar_h(), b = ui_stats_bar_button();

        CHECK(h == ui_row_top(8 + rows) - ui_row_top(8) + 2);
        CHECK(l.panels[UI_STATS].y + ui_row_top(8) - 2 + h <= l.panels[UI_STATS].y + l.panels[UI_STATS].h);
        CHECK(b >= 20);
        CHECK(b <= 36);
        CHECK(h - 2 * b - 13 >= 0); /* the slider has a track to travel */
    }
}

TEST_CASE("layout: the right column's panels, and the spells' rows move it down")
{
    modern();
    Layout &l = client().layout;
    int x0 = 1920 - 330;
    CHECK(l.panels[UI_INFO].w == 158);
    CHECK(l.panels[UI_INFO].h == 45);
    CHECK(l.panels[UI_INFO].x == x0 + 168);
    CHECK(l.panels[UI_VITALS].w == 158);
    CHECK(l.panels[UI_VITALS].h == 42);
    int worn_y = l.panels[UI_WORN].y;
    /* two rows tall whatever is active: the panels do not jump about as spells come and go */
    CHECK(l.right_spell_rows == UI_SPELL_ROWS);
    CHECK(l.panels[UI_SPELLS].h == UI_SPELL_ROWS * UI_SPELL_H + 4);
    CHECK(l.windows[W_SPELLS].h == 22 + 2 + UI_SPELL_ROWS * UI_SPELL_H + 4);
    CHECK(l.panels[UI_WORN].y == worn_y); /* the character's window is its own */
}

TEST_CASE("layout: the stats rows, with the section gaps")
{
    modern();
    Layout &l = client().layout;
    CHECK(ui_row_top(0) == 2);
    CHECK(ui_row_at(2) == 0);
    CHECK(ui_row_at(2 + 14) == 1);
    CHECK(ui_row_at(2 + 13) == 0);
    ui_fit_skills(10, 0);
    client().screen.skill_pos = 0;
    CHECK(ui_row_top(7) == 2 + 7 * 14);
    CHECK(ui_row_top(8) == 2 + 8 * 14 + 34);
    CHECK(ui_row_top(9) == 2 + 9 * 14 + 34);
    CHECK(ui_row_at(ui_row_top(8)) == 8);
    CHECK(ui_row_at(ui_row_top(8) - 1) == -1); /* the skills' title bar */
    int update = 8 + l.skill_rows;
    CHECK(ui_row_at(ui_row_top(update)) == update);
    CHECK(ui_row_at(ui_row_top(update) + 14) == -1);
    CHECK(ui_row_at(ui_row_top(update + 1) + 1) == -1); /* nothing below Update */
    /* scrolled past the learned skills: a spell row, and Update after the spells */
    ui_fit_skills(3, 0);
    client().screen.skill_pos = 5;
    CHECK(ui_row_top(8) == 2 + 8 * 14 + 34 + 34);
    client().screen.skill_pos = 0;
}

TEST_CASE("layout: every place of the equipment is found under its own picture, and none beside them")
{
    modern();
    for (int n = 0; n < EQUIP_PLACES; n++) {
        const ui_rect r = ui_equip_rect(n);

        CHECK(ui_equip_place(r.x, r.y) == n);
        CHECK(ui_equip_place(r.x + r.w - 1, r.y + r.h - 1) == n);
    }
    const ui_rect first = ui_equip_rect(0), last = ui_equip_rect(EQUIP_PLACES - 1);

    CHECK(ui_equip_place(first.x - 2, first.y) == -1);
    CHECK(ui_equip_place(first.x + 34, first.y) == -1); /* the character stands between the columns */
    CHECK(ui_equip_place(first.x, first.y - 2) == -1);
    CHECK(ui_equip_place(last.x, last.y + 34) == -1);
    CHECK(first.x < last.x);
    CHECK(first.y < last.y);
}

/* ---- the purse ---- */

namespace {
/* a modern layout, a character with `gold` coins (in silver), nothing held, a socket for the take */
struct PurseScene {
    WithRenderer rr;
    WithSocket net;
    WithSound sound;
    PurseScene(int gold)
    {
        static cmap tiles[TILEX * TILEY]; /* a click may land on the world */

        client().world.map = tiles;
        modern();
        memset(&client().world.pl, 0, sizeof(client().world.pl));
        client().world.pl.gold = gold;
        client().input.selected_char = 0;
        client().purse.key(27); /* closed, whatever an earlier case left */
    }
    /* the amount asked for since the last call, -1 = nothing was sent */
    int taken()
    {
        const std::string sent = net.sent(), take = "take money ";

        if (sent.empty()) {
            return -1;
        }
        REQUIRE(sent.starts_with(take));
        return std::stoi(sent.substr(take.size()));
    }
};
} // namespace

TEST_CASE("purse: the table shows gold and silver, in one row or in two")
{
    PurseScene s(25050);
    const struct ui_rect &p = client().layout.panels[UI_PURSE];
    REQUIRE(p.w > 2 * p.h);
    purse_panel.draw();
    CHECK(s.rr.said(std::to_string(p.x + 34) + "," + std::to_string(p.y + 11) + ",1 Gold     250"));
    CHECK(s.rr.said(std::to_string(p.x + p.w / 2 + 34) + "," + std::to_string(p.y + 11) + ",1 Silver  50"));
    /* a square panel: two rows. Exactly twice as wide as high is still two rows */
    s.rr.texts.clear();
    client().layout.panels[UI_PURSE] = {p.x, p.y, 2 * p.h, p.h};
    purse_panel.draw();
    CHECK(s.rr.said(std::to_string(p.x + 36) + "," + std::to_string(p.y + 10) + ",1 Gold       250"));
    CHECK(s.rr.said(std::to_string(p.x + 36) + "," + std::to_string(p.y + 40) + ",1 Silver      50"));
    s.rr.texts.clear();
    client().layout.panels[UI_PURSE] = {p.x, p.y, 2 * p.h + 1, p.h}; /* a hair wider: one row */
    purse_panel.draw();
    CHECK(s.rr.said(std::to_string(p.x + 34) + "," + std::to_string(p.y + 11) + ",1 Gold     250"));
    s.rr.texts.clear();
    client().layout.panels[UI_PURSE] = {p.x, p.y, 0, 0}; /* no room for it */
    purse_panel.draw();
    CHECK(s.rr.texts.empty());
}

TEST_CASE("purse: a click on a pile opens the window with that pile's field")
{
    PurseScene s(25050);
    struct ui_rect p = client().layout.panels[UI_PURSE];
    CHECK(!client().purse.mouse(p.x - 1, p.y + 5, MS_LB_UP));
    CHECK(!client().purse.active());
    CHECK(client().purse.mouse(p.x + 5, p.y + 5, MS_MOVE));
    CHECK(client().input.cursor_type == CT_TAKE);
    CHECK(!client().purse.active()); /* only the button release opens it */
    /* a wide purse: the left half is the gold */
    CHECK(client().purse.mouse(p.x + p.w / 2 - 1, p.y + 5, MS_LB_UP));
    CHECK(client().purse.active());
    client().purse.character('7');
    client().purse.character(13);
    CHECK(s.taken() == 700);
    client().purse.key(27);
    CHECK(!client().purse.active());
    CHECK(client().purse.mouse(p.x + p.w / 2, p.y + 5, MS_LB_UP)); /* the right half: silver */
    client().purse.character('7');
    client().purse.character(13);
    CHECK(s.taken() == 7);
    /* two rows: the top 30 pixels are the gold, the rest the silver; exactly twice as wide is two rows */
    client().purse.key(27);
    client().layout.panels[UI_PURSE] = {p.x, p.y, 2 * p.h, p.h};
    REQUIRE(p.h >= 31);
    CHECK(client().purse.mouse(p.x + p.h + 5, p.y + 29,
                               MS_LB_UP)); /* the right of a square-ish panel: still the gold */
    client().purse.character('3');
    client().purse.character(13);
    CHECK(s.taken() == 300);
    client().purse.key(27);
    CHECK(client().purse.mouse(p.x + 5, p.y + 30, MS_LB_UP));
    client().purse.character('3');
    client().purse.character(13);
    CHECK(s.taken() == 3);
    client().purse.key(27);
    client().layout.panels[UI_PURSE] = {p.x, p.y, 2 * p.h + 1, p.h}; /* a hair wider than twice: one row */
    CHECK(client().purse.mouse(p.x + p.h + 5, p.y + 5, MS_LB_UP));
    client().purse.character('3');
    client().purse.character(13);
    CHECK(s.taken() == 3); /* the right half: silver */
    client().purse.key(27);
    client().layout.panels[UI_PURSE] = {p.x, p.y, 0, 0};
    CHECK(!client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP)); /* no purse (classic) */
}

TEST_CASE("purse: typed amounts never exceed the purse, and Take needs something and free hands")
{
    PurseScene s(25050); /* 250 gold, 50 silver */
    struct ui_rect p = client().layout.panels[UI_PURSE];
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    client().purse.character('9');
    client().purse.character('9');
    client().purse.character('9');
    client().purse.character(13);
    CHECK(s.taken() == 25000); /* 250 gold, not 248 or 999 */
    CHECK(!client().purse.active());
    /* the silver: at most 99, and not more than what is left of the purse's silver */
    client().purse.mouse(p.x + p.w - 5, p.y + 5, MS_LB_UP);
    client().purse.character('9');
    client().purse.character('9');
    client().purse.character('9');
    client().purse.character(13);
    CHECK(s.taken() == 99);
    client().purse.key(27);
    /* both: the sum is cut to the purse */
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    for (int n = 0; n < 3; n++) {
        client().purse.character('9');
    }
    client().purse.key(9); /* Tab: the silver */
    client().purse.character('9');
    client().purse.character('9');
    client().purse.character('9');
    client().purse.character(13);
    CHECK(s.taken() == 25050);
    /* nothing typed: nothing is taken and the window stays */
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    client().purse.character(13);
    CHECK(s.taken() == -1);
    CHECK(client().purse.active());
    /* an empty purse */
    client().world.pl.gold = 0;
    client().purse.character('5');
    client().purse.character(13);
    CHECK(s.taken() == -1);
    client().world.pl.gold = 25050;
    /* money already on the cursor: refused, the window stays and says why */
    client().purse.key(27);
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    client().purse.character('5');
    client().world.pl.citem = 1234;
    client().purse.character(13);
    CHECK(s.taken() == -1);
    CHECK(client().purse.active());
    s.rr.texts.clear();
    draw_overlays();
    CHECK(s.rr.said(std::to_string(client().layout.panels[UI_DIALOG].x + 10) + "," +
                    std::to_string(client().layout.panels[UI_DIALOG].y + 106) + ",0 Put down what you hold first."));
    client().world.pl.citem = 0;
    client().purse.character(13);
    CHECK(s.taken() == 500);
    /* exactly everything is allowed */
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    client().purse.character('2');
    client().purse.character('5');
    client().purse.character('0');
    client().purse.key(9);
    client().purse.character('5');
    client().purse.character('0');
    client().purse.character(13);
    CHECK(s.taken() == 25050);
}

TEST_CASE("purse: digits, Backspace, Tab and the longest number")
{
    PurseScene s(2000000000);
    struct ui_rect p = client().layout.panels[UI_PURSE];
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    for (char c = '0'; c <= '9'; c++) { /* '9' counts, and a 0 first adds nothing */
        client().purse.character(c);
    }
    client().purse.character(13);
    CHECK(s.taken() == 1234567800); /* 8 digits: the 9th is refused */
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    client().purse.character('a'); /* not a digit */
    client().purse.character('/');
    client().purse.character(':');
    client().purse.character('5');
    client().purse.key(65); /* a key the window does not use */
    client().purse.key(8);  /* Backspace: 5 -> 0 */
    client().purse.key(8);
    client().purse.character('4');
    client().purse.character('2');
    client().purse.character('3');
    client().purse.key(8); /* 423 -> 42 */
    client().purse.character(13);
    CHECK(s.taken() == 4200);
    /* the 9th digit is refused once the number has 8 */
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    client().purse.character('1');
    for (int n = 0; n < 7; n++) {
        client().purse.character('0');
    }
    client().purse.character('1');
    client().purse.character(13);
    CHECK(s.taken() == 10000000 * 100);
}

TEST_CASE("purse: the window's buttons and fields")
{
    PurseScene s(25050);
    struct ui_rect p = client().layout.panels[UI_PURSE], d = client().layout.panels[UI_DIALOG];
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    REQUIRE(client().purse.active());
    /* a click on the silver field (200,50,40x14) focuses it; its edges count as in at the top left only */
    client().purse.dialog_mouse(d.x + 200, d.y + 50, MS_LB_UP);
    client().purse.character('4');
    client().purse.dialog_mouse(d.x + 199, d.y + 50, MS_LB_UP); /* just left of it: nothing, the focus stays */
    client().purse.character('2');
    client().purse.dialog_mouse(d.x + 200 + 40, d.y + 50, MS_LB_UP); /* just right of it */
    client().purse.character('1');
    client().purse.dialog_mouse(d.x + 60, d.y + 50 + 14, MS_LB_UP); /* just below the gold field: the focus stays */
    client().purse.character('1');
    client().purse.dialog_mouse(d.x + 200, d.y + 50 + 14, MS_LB_UP); /* just below it */
    client().purse.dialog_mouse(d.x + 200, d.y + 49, MS_LB_UP);      /* just above it */
    client().purse.dialog_mouse(d.x + 60, d.y + 50, MS_LB_UP);       /* the gold field's own corner */
    client().purse.character('5');
    client().purse.dialog_mouse(d.x + 60 + 71, d.y + 50 + 13, MS_LB_UP); /* its last pixel */
    client().purse.character('6');
    client().purse.dialog_mouse(d.x + 50, d.y + 80, MS_MOVE); /* hover over Take: nothing is sent */
    CHECK(s.taken() == -1);
    s.rr.fills.clear();
    draw_overlays();
    CHECK(s.rr.filled_with(rgb565(15, 0, 0))); /* the hovered button's red */
    s.rr.texts.clear();
    draw_overlays();
    CHECK(s.rr.said(std::to_string(d.x + 10) + "," + std::to_string(d.y + 26) + ",1 You have 250G 50S"));
    CHECK(s.rr.said(std::to_string(d.x + 10) + "," + std::to_string(d.y + 106) +
                    ",3 Tab: next  Enter: take  Esc: cancel"));
    client().purse.dialog_mouse(d.x + 150, d.y + 80, MS_LB_UP); /* Cancel */
    CHECK(!client().purse.active());
    s.rr.texts.clear();
    draw_overlays();
    CHECK(s.rr.texts.empty());
    client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    client().purse.character('8');
    client().purse.dialog_mouse(d.x + 50, d.y + 80, MS_LB_UP); /* Take */
    CHECK(s.taken() == 800);
    CHECK(!client().purse.active());
}

/* ---- the spells' timer ---- */

/* a recorded text without its "x,y,font " prefix */
static std::string shown(const std::string &t)
{
    return t.substr(t.find(' ') + 1);
}

/* a spell in slot n that the server sent: `left` of `duration` ticks to go, now */
static void set_spell(int n, int sprite, int left, int duration, int perm = 0)
{
    client().world.pl.spell[n] = sprite;
    client().world.pl.spell_end[n] = client().world.ticker + left;
    client().world.pl.spell_duration[n] = duration;
    client().world.pl.spell_perm[n] = perm;
}

TEST_CASE("panels: a spell shows its exact time left from the first packet and counts down by the ticker")
{
    PurseScene s(0);
    client().world.ticker = 100;
    set_spell(0, 5, 90 * TICKS, 120 * TICKS);
    CHECK(spell_ticks_left(0) == 90 * TICKS);
    CHECK(spell_ticks_left(3) == -1); /* an empty slot */
    s.rr.texts.clear();
    spells_panel.draw();
    REQUIRE(s.rr.texts.size() == 1);
    CHECK(shown(s.rr.texts[0]) == "1:30");
    client().world.ticker += 10 * TICKS + 1; /* 80 s and a tick left: a started second counts */
    CHECK(spell_ticks_left(0) == 80 * TICKS - 1);
    s.rr.texts.clear();
    spells_panel.draw();
    REQUIRE(s.rr.texts.size() == 1);
    CHECK(shown(s.rr.texts[0]) == "1:20");
    client().world.ticker += 10000 * TICKS; /* long past: never negative */
    CHECK(spell_ticks_left(0) == 0);
    s.rr.texts.clear();
    spells_panel.draw();
    REQUIRE(s.rr.texts.size() == 1);
    CHECK(shown(s.rr.texts[0]) == "0:00");
}

TEST_CASE("panels: the time under a spell is minutes and seconds, hours and minutes from an hour on")
{
    char buf[16];
    struct {
        int ticks;
        const char *text;
    } cases[] = {{0, "0:00"},
                 {1, "0:01"},
                 {TICKS, "0:01"},
                 {TICKS + 1, "0:02"},
                 {59 * TICKS, "0:59"},
                 {60 * TICKS, "1:00"},
                 {(10 * 60 + 5) * TICKS, "10:05"},
                 {(59 * 60 + 59) * TICKS, "59:59"},
                 {3600 * TICKS, "1h00"},
                 {(3600 + 65 * 60) * TICKS, "2h05"},
                 {-5, "0:00"}};

    for (auto &c : cases) {
        spell_time_text(c.ticks, buf, sizeof(buf));
        CHECK(std::string(buf) == c.text);
    }
}

TEST_CASE("panels: a spell that does not run out shows no time and a whole icon")
{
    PurseScene s(0);
    client().world.ticker = 100;
    set_spell(2, 5, 0, 0, 1);
    CHECK(spell_ticks_left(2) == -1);
    CHECK(spell_sixteenths(2) == 16);
    s.rr.sprites.clear();
    s.rr.texts.clear();
    spells_panel.draw();
    REQUIRE(s.rr.sprites.size() == 1);
    CHECK(s.rr.sprites[0][3] == 0);
    CHECK(s.rr.texts.empty());
}

TEST_CASE("panels: the spell icon fades as its time runs out, and no bar is drawn")
{
    PurseScene s(0);
    client().world.ticker = 100;
    /* (ticks left of 1600, the sixteenths they are, the fade) */
    struct {
        int left, sixteenths, fade;
    } cases[] = {{1600, 16, 0}, {1500, 15, 0}, {800, 8, 7}, {99, 0, 15}, {0, 0, 15}};

    for (auto &c : cases) {
        set_spell(0, 5, c.left, 1600);
        CHECK(spell_sixteenths(0) == c.sixteenths);
        s.rr.sprites.clear();
        s.rr.fills.clear();
        spells_panel.draw();
        REQUIRE(s.rr.sprites.size() == 1);
        CHECK(s.rr.sprites[0][0] == 5);
        CHECK(s.rr.sprites[0][3] == c.fade);
        CHECK(s.rr.fills.empty());
    }
    set_spell(0, 5, 100, 0); /* no length: no division by zero */
    CHECK(spell_sixteenths(0) == 16);
    client().world.pl.spell[0] = 0;
    s.rr.texts.clear();
    spells_panel.draw();
    CHECK(s.rr.texts.size() == 1); /* "No spells active." */
}

TEST_CASE("panels: active spells are packed in cells as wide as their time, as many to a row as fit")
{
    PurseScene s(0);
    client().world.ticker = 100;
    int per_row = client().layout.panels[UI_SPELLS].w / UI_SPELL_W;

    REQUIRE(per_row >= 7);
    for (int n = 0; n < 3; n++) {
        set_spell(n, 5 + n, 60 * TICKS, 120 * TICKS);
    }
    s.rr.sprites.clear();
    spells_panel.draw();
    REQUIRE(s.rr.sprites.size() == 3);
    CHECK(s.rr.sprites[1][1] - s.rr.sprites[0][1] == UI_SPELL_W); /* side by side, no gap beyond the cell */
    CHECK(s.rr.sprites[2][1] - s.rr.sprites[1][1] == UI_SPELL_W);
    CHECK(s.rr.sprites[1][2] == s.rr.sprites[0][2]);
}

TEST_CASE("panels: the compass starts the walk and lights the arrow under the mouse")
{
    PurseScene s(0);
    const struct ui_rect &p = client().layout.panels[UI_AUTOWALK];
    const int hover_col = (int)rgb565(31, 56, 10), walking_col = (int)rgb565(31, 63, 12);
    const int dirs[4] = {1, 4, 2, 3}; /* North, East, West, South */
    client().input.xmove = 0;
    CHECK(!client().autowalk.mouse(p.x - 1, p.y + 5, MS_MOVE));
    CHECK(p.x == client().layout.panels[UI_MINIMAP].x); /* the compass is the map's box */
    CHECK(p.w == client().layout.panels[UI_MINIMAP].w);
    CHECK(p.h == client().layout.panels[UI_MINIMAP].h);
    for (int n = 0; n < 4; n++) { /* one square in each corner, inside the box */
        const struct ui_rect &q = ui_walk_square(n);
        CHECK(q.x >= 0);
        CHECK(q.y >= 0);
        CHECK(q.x + q.w <= p.w);
        CHECK(q.y + q.h <= p.h);
        CHECK((q.x < p.w / 2) == (n % 2 == 0)); /* north and west on the left, east and south on the right */
        CHECK((q.y < p.h / 2) == (n < 2));      /* north and east on top */
    }
    for (int n = 0; n < 4; n++) {
        const struct ui_rect &q = ui_walk_square(n);
        client().input.xmove = 0;
        s.rr.fills.clear();
        CHECK(client().autowalk.mouse(p.x + q.x + q.w / 2, p.y + q.y + q.h / 2, MS_MOVE));
        autowalk_panel.draw();
        CHECK(s.rr.filled_with(hover_col));
        CHECK(client().input.xmove == 0);
        /* the arrow of the direction being walked is the bright one */
        client().input.xmove = dirs[n];
        client().autowalk.mouse(p.x, p.y, MS_MOVE); /* no square under it: no hover */
        s.rr.fills.clear();
        autowalk_panel.draw();
        CHECK(s.rr.filled_with(walking_col));
        CHECK(!s.rr.filled_with(hover_col));
    }
    /* every pixel of the panel: a click counts in a square or within 2 pixels of it (the last square wins) */
    for (int y = 0; y < p.h; y++) {
        for (int x = 0; x < p.w; x++) {
            int want = 0;
            for (int n = 0; n < 4; n++) {
                const struct ui_rect &q = ui_walk_square(n);
                if (x >= q.x - 2 && x < q.x + q.w + 2 && y >= q.y - 2 && y < q.y + q.h + 2) {
                    want = dirs[n];
                }
            }
            client().input.xmove = 0;
            CHECK(client().autowalk.mouse(p.x + x, p.y + y, MS_LB_UP) ==
                  (want != 0)); /* the rest of the box is the map */
            CHECK(client().input.xmove == want);
        }
    }
    CHECK(s.sound.played > 0);
    client().layout.panels[UI_AUTOWALK] = {p.x, p.y, 0, 0}; /* classic: none */
    CHECK(!client().autowalk.mouse(p.x + 40, p.y + 40, MS_LB_UP));
    s.rr.fills.clear();
    autowalk_panel.draw();
    CHECK(s.rr.fills.empty());
}

TEST_CASE("layout: a shop opens in the middle of the world")
{
    for (auto size : {std::pair<int, int>{1920, 1080}, {1366, 768}, {1024, 768}}) {
        client().layout = Layout{};
        layout_modern(size.first, size.second);
        const Layout &l = client().layout;
        const struct ui_rect &s = l.panels[UI_SHOP];
        CHECK(s.x == l.world.x + (l.world.w - s.w) / 2);
        CHECK(s.y == l.world.y + (l.world.h - s.h) / 2);
    }
}

TEST_CASE("panels: an open window is the modal panel and takes keys, characters and the mouse")
{
    PurseScene s(25050);
    struct ui_rect p = client().layout.panels[UI_PURSE];
    CHECK(modal_panel() == nullptr);
    s.rr.texts.clear();
    draw_overlays();
    CHECK(s.rr.texts.empty());
    purse_panel.mouse(p.x + 5, p.y + 5, MS_LB_UP);
    REQUIRE(modal_panel() == &purse_dialog_panel);
    modal_panel()->character('4');
    modal_panel()->key(9); /* Tab */
    modal_panel()->character('2');
    modal_panel()->character(13);
    CHECK(s.taken() == 402);
    CHECK(modal_panel() == nullptr);
    CHECK(!purse_panel.modal);
    CHECK(purse_panel.is_active());
}

TEST_CASE("commands: the world actions go out as framed messages")
{
    PurseScene s(0);

    client().commands.move(1010, 2017);
    client().commands.pickup(3, 4);
    client().commands.look(0x8005);
    client().commands.autolook(77);
    client().commands.attack(1344);
    client().commands.mode(2);
    client().commands.exit_game();
    client().commands.ctick(4800);
    client().commands.say("Hello, there!");
    client().commands.reset();
    client().commands.shop(0x8009, 70);
    client().commands.give(5);
    CHECK(s.net.sent() == "move 1010,2017\n"
                          "take 3,4\n"
                          "look depot of 5\n"
                          "ask the name of 77\n"
                          "attack 1344\n"
                          "speed 2\n"
                          "leave\n"
                          "tick 4800\n"
                          "say Hello, there!\n"
                          "stop\n"
                          "shop depot of 9 slot 70\n"
                          "give 5");
}

TEST_CASE("buttons: the toggles and the user buttons")
{
    PurseScene s(0);
    auto &pd = client().settings.pdata;
    int h = pd.show_proz, hide = pd.hide, names = pd.show_names, trees = client().settings.hide_trees;
    button_command(3);
    button_command(5);
    button_command(6);
    CHECK(client().settings.hide_trees == trees);
    button_command(7);
    CHECK(int(pd.show_proz) == 1 - h);
    CHECK(int(pd.hide) == 1 - hide);
    CHECK(int(pd.show_names) == 1 - names);
    CHECK(client().settings.hide_trees == 1 - trees);
    button_command(8); /* nothing */
    button_command(99);
    CHECK(int(pd.show_proz) == 1 - h);
    CHECK(s.net.sent() == "");
    client().logout = Logout{};
    button_command(11); /* Exit warns once, then the server is asked */
    CHECK(s.net.sent() == "");
    button_command(11);
    CHECK(s.net.sent() == "leave");
    client().logout = Logout{};
    /* the modes go to the server */
    button_command(0);
    button_command(1);
    button_command(2);
    CHECK(s.net.sent() == "speed 2\nspeed 1\nspeed 0");
    /* a user button: unassigned says so, a right click assigns the last right-clicked skill, again clears it */
    pd.xbutton[2].skill_nr = -1;
    button_command(18);
    CHECK(s.net.sent() == "");
    client().input.last_skill = 7;
    button_help(18);
    CHECK(int(pd.xbutton[2].skill_nr) == 7);
    CHECK(std::string(pd.xbutton[2].name) == "Lock-Pi"); /* seven letters of Lock-Picking */
    button_command(18);
    CHECK(s.net.sent() == "skill 7 on 0");
    button_help(18);
    CHECK(int(pd.xbutton[2].skill_nr) == -1);
    CHECK(std::string(pd.xbutton[2].name) == "-");
}

namespace {

/* the windows at 1920 x 1080 with a skill list and a backpack too long for theirs, clicked through mouse() */
struct ScrollScene {
    PurseScene s{0};
    static constexpr int skills = 30, rows = 8;
    ScrollScene()
    {
        Layout &l = client().layout;

        client().input = InputState{};
        client().screen = ScreenState{};
        app().init_done = 1;
        l.skill_cap = rows;
        l.windows[W_STATS].sized = l.windows[W_BACKPACK].sized = true;
        ui_fit_skills(skills, 10);
        l.inv_cols = 8;
        l.inv_rows = 2;
        ui_place_window(W_BACKPACK);
    }
    void click(int x, int y, int state = MS_LB_UP)
    {
        mouse(x, y, state);
    }
};

} // namespace

TEST_CASE("skills: a click on the drawn arrows scrolls the list, to its ends and no further")
{
    ScrollScene t;
    const ui_rect p = client().layout.panels[UI_STATS];
    /* the bar as stats_frame draws it: 15 wide at the tables' right end, an arrow button at each end */
    const int x = p.x + 207 + client().layout.stat_wide + client().layout.stat_base + 5;
    const int last = ScrollScene::skills - ScrollScene::rows;
    /* the window and its bar grow as the spell rows come into view: they are fitted before every click, as every
       frame does (draw_frame) */
    auto top = [&] {
        ui_fit_skills(ScrollScene::skills, 10);
        return p.y + ui_row_top(8) - 2;
    };
    auto up = [&] {
        t.click(x, top() + ui_stats_bar_button() / 2);
    };
    auto down = [&] {
        t.click(x, top() + ui_stats_bar_h() - ui_stats_bar_button() / 2);
    };

    down();
    CHECK(client().screen.skill_pos == 2);
    up();
    CHECK(client().screen.skill_pos == 0);
    up();
    CHECK(client().screen.skill_pos == 0);
    client().screen.skill_pos = 1; /* half a step from the end is still scrolled */
    up();
    CHECK(client().screen.skill_pos == 0);
    client().screen.skill_pos = last - 1;
    down();
    CHECK((int)client().screen.skill_pos == last);
    down();
    CHECK((int)client().screen.skill_pos == last);
    CHECK(t.s.net.sent() == ""); /* and no skill was used or raised */

    ui_fit_skills(ScrollScene::rows, 2); /* everything fits: there is no bar */
    client().screen.skill_pos = 0;
    for (int y = p.y; y < p.y + client().layout.panels[UI_STATS].h; y++) {
        t.click(x, y);
    }
    CHECK(client().screen.skill_pos == 0);
}

TEST_CASE("backpack: a click on the arrows scrolls it by a row, to its ends and no further")
{
    ScrollScene t;
    const ui_rect p = client().layout.panels[UI_INV];
    const int x = p.x + 8 * 35 + 6, up = p.y + 17, down = p.y + 2 * 35 - 17;

    t.click(x, down);
    CHECK(client().screen.inv_pos == 8);
    t.click(x, up);
    t.click(x, up);
    CHECK(client().screen.inv_pos == 0);
    client().screen.inv_pos = UI_INV_SLOTS - 16;
    t.click(x, down);
    CHECK(client().screen.inv_pos == UI_INV_SLOTS - 16);
    CHECK(t.s.net.sent() == "");
}

TEST_CASE("shop: a click on the grid's cells past the 62 slots does nothing")
{
    PurseScene s(0);
    const struct ui_rect &p = client().layout.panels[UI_SHOP];
    client().world.show_shop = 1;
    client().world.shop.nr = 9;
    memset(client().world.shop.item, 0, sizeof(client().world.shop.item));
    auto click = [&](int tx, int ty, int state) {
        client().input.hightlight = 0;
        return mouse_shop(p.x + tx * 35 + 5, p.y + 1 + ty * 35 + 5, state);
    };
    CHECK(click(5, 7, MS_LB_UP) == 1); /* slot 61: the last one */
    CHECK(s.net.sent() == "shop 9 slot 61");
    CHECK(client().input.hightlight == HL_SHOP);
    CHECK(click(6, 7, MS_LB_UP) == 1); /* 62 and 63 do not exist */
    CHECK(s.net.sent() == "");
    CHECK(client().input.hightlight == 0);
    CHECK(click(7, 7, MS_RB_UP) == 1);
    CHECK(s.net.sent() == "");
    CHECK(click(0, 8, MS_LB_UP) == 1); /* the row below the grid */
    CHECK(s.net.sent() == "");
    CHECK(click(3, 8, MS_RB_UP) == 1);
    CHECK(s.net.sent() == "");
    client().world.show_shop = 0;
}

/* ---- the chat's lines ---- */

namespace {
/* the log holds `texts` (the newest first) and the chat is `cols` characters wide */
void set_log(const std::vector<std::string> &texts, int cols, int lines = 4)
{
    memset(client().chat.logtext, 0, sizeof(client().chat.logtext));
    for (size_t i = 0; i < texts.size(); i++) {
        snprintf(client().chat.logtext[i], UI_LOG_WIDTH, "%s", texts[i].c_str());
    }
    client().chat.wrapped_width = 0; /* (Chat::add would have said so) */
    client().layout.log_cols = cols;
    client().layout.log_lines = lines;
    client().chat.logstart = 0;
}
/* the wrapped lines as text, the newest first */
std::vector<std::string> wrapped()
{
    std::vector<std::string> out;
    for (const LogLine &l : log_wrap()) {
        out.push_back(std::string(client().chat.logtext[l.entry] + l.off, (size_t)l.len));
    }
    return out;
}
} // namespace

TEST_CASE("chat: lines are cut to the chat's width, and cut again when the width changes")
{
    using V = std::vector<std::string>;
    /* an entry's pieces read top to bottom; the list runs newest first */
    set_log({"one two three four five", "short"}, 12); /* 11 characters a line */
    CHECK(wrapped() == V{"five", "three four", "one two", "short"});
    set_log({"one two three four five", "short"}, 30); /* a wider chat: the same entries, fewer lines */
    CHECK(wrapped() == V{"one two three four five", "short"});
    set_log({"abcdefghijklmnopqrstuvwxyz"}, 12); /* no space to cut at: the word is cut */
    CHECK(wrapped() == V{"wxyz", "lmnopqrstuv", "abcdefghijk"});
    set_log({"abcdefghijk", "abcdefghijkl"}, 12); /* 11 fit, 12 do not */
    CHECK(wrapped() == V{"abcdefghijk", "l", "abcdefghijk"});
    set_log({}, 12);
    CHECK(wrapped().empty());
    /* the lines are kept from frame to frame: a new entry and another width are seen at once */
    client().chat.add("one two three", 0);
    CHECK(wrapped() == V{"three", "one two"});
    client().chat.add("new", 0);
    CHECK(wrapped() == V{"new", "three", "one two"});
    client().layout.log_cols = 30;
    CHECK(wrapped() == V{"new", "one two three"});
}

TEST_CASE("chat: the log scrolls back only to its oldest line")
{
    set_log({"a b c d e f g h i j", "x"}, 8, 2); /* seven characters a line: "i j", "e f g h", "a b c d", then "x" */
    CHECK(log_wrap().size() == 4);
    CHECK(log_scroll_max() == 2);
    set_log({"x"}, 6, 2);
    CHECK(log_scroll_max() == 0);
}

TEST_CASE("purse: holding something, a click on a pile opens nothing")
{
    PurseScene s(25050);
    struct ui_rect p = client().layout.panels[UI_PURSE];
    client().world.pl.citem = 1234;
    CHECK(client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP) == 1); /* the click is still the purse's */
    CHECK(!client().purse.active());
    client().world.pl.citem = 0;
    CHECK(client().purse.mouse(p.x + 5, p.y + 5, MS_LB_UP) == 1);
    CHECK(client().purse.active());
    client().purse.key(27);
}

TEST_CASE("minimap: a tile east is right and down, a tile north right and up, whatever the zoom")
{
    for (int zoom = 1; zoom <= 8; zoom++) {
        int dx, dy;
        /* a tile's middle: X = zoom * (dx + dy), Y = zoom * (dx - dy) / 2 */
        for (int tx = -5; tx <= 5; tx++) {
            for (int ty = -5; ty <= 5; ty++) {
                ui_iso_tile(zoom * (tx + ty), zoom * (tx - ty) / 2, zoom, &dx, &dy);
                if ((tx - ty) % 2 == 0) { /* an odd zoom puts the middle between two pixel rows */
                    CHECK(dx == tx);
                    CHECK(dy == ty);
                }
            }
        }
        ui_iso_tile(0, 0, zoom, &dx, &dy);
        CHECK(dx == 0);
        CHECK(dy == 0);
        ui_iso_tile(2 * zoom, 0, zoom, &dx, &dy); /* right: east and north together */
        CHECK(dx == 1);
        CHECK(dy == 1);
        ui_iso_tile(0, zoom, zoom, &dx, &dy); /* down: east, and south */
        CHECK(dx == 1);
        CHECK(dy == -1);
        ui_iso_tile(-1, 0, zoom, &dx, &dy); /* one pixel left of the middle: the tile behind */
        CHECK(dx == -1);
        CHECK(dy == -1);
    }
}

TEST_CASE("panels: a ninth spell starts a second row inside the window, which is two rows tall already")
{
    PurseScene s(0);
    client().world.ticker = 100;
    for (int n = 0; n < 9; n++) {
        set_spell(n, 5 + n, 60 * TICKS, 120 * TICKS);
    }
    REQUIRE(client().layout.right_spell_rows == 2); /* the window was this tall before the ninth came */
    s.rr.sprites.clear();
    spells_panel.draw();
    REQUIRE(s.rr.sprites.size() == 9);
    CHECK(s.rr.sprites[8][1] == s.rr.sprites[0][1]); /* back at the left edge */
    CHECK(s.rr.sprites[8][2] - s.rr.sprites[0][2] == UI_SPELL_H);
}

TEST_CASE("the Menu: its buttons are on top of every other window on every canvas size")
{
    for (const auto &size : {std::pair{1024, 768}, std::pair{1366, 768}, std::pair{1920, 1080}, std::pair{2560, 1440},
                             std::pair{2560, 1080}, std::pair{3440, 1440}, std::pair{1280, 720}}) {
        modern(size.first, size.second);
        for (int i = 0; i < menu_button_count(); i++) {
            const MenuButton &m = menu_button(i);
            const ui_rect r = ui_menu_cell(m.col, m.row);

            INFO("canvas ", size.first, "x", size.second, " button ", m.label);
            CHECK(ui_window_at(r.x + r.w / 2, r.y + r.h / 2) == W_MENU);
            CHECK(ui_window_at(r.x + 1, r.y + 1) == W_MENU);
            CHECK(ui_window_at(r.x + r.w - 2, r.y + r.h - 2) == W_MENU);
        }
    }
}

TEST_CASE("the Menu: its rows are in groups below each other, each heading left of its buttons and inside the window")
{
    modern();
    const ui_rect &p = client().layout.panels[UI_MENU];
    int bottom = p.y;

    CHECK(p.w == client().layout.windows[W_BACKPACK].w); /* as wide as what stands above it */
    REQUIRE(menu_headings().size() == 3);
    for (int row = 0; row < 5; row++) {
        const ui_rect first = ui_menu_cell(0, row), last = ui_menu_cell(3, row);
        const auto &all = menu_headings();
        const auto h = std::find_if(all.begin(), all.end(), [row](const MenuHeading &x) { return x.row == row; });

        CHECK(first.y >= bottom + (row == 1 ? 1 : 4)); /* the windows' two rows are one group */
        CHECK(last.x + last.w <= p.x + p.w - 4);
        bottom = first.y + first.h;
        if (h != all.end()) {
            const ui_point at = ui_menu_heading(row);

            INFO(h->text);
            CHECK(at.x >= p.x + 4);
            CHECK(at.x + 6 * (int)strlen(h->text) < first.x);
            CHECK(at.y >= first.y);
            CHECK(at.y < first.y + first.h);
        }
    }
    CHECK(bottom <= p.y + p.h - 4);
}

TEST_CASE("the Menu: when the game is over Exit is left and ends the program, whatever was open over the world")
{
    modern();
    app().init_done = 1;
    client().logout.do_exit = 1;
    client().purse.open = true; /* it takes every click while the game runs */
    REQUIRE(menu_button_count() == 1);
    CHECK(std::string(menu_button(0).label) == "Exit");
    CHECK(menu_headings().empty());
    const auto click = [](int col, int row) {
        const ui_rect r = ui_menu_cell(col, row);

        mouse(r.x + r.w / 2, r.y + r.h / 2, MS_LB_DOWN);
        mouse(r.x + r.w / 2, r.y + r.h / 2, MS_LB_UP);
    };
    const bool stats_closed = client().layout.windows[W_STATS].closed;

    click(0, 0); /* where Stats was */
    CHECK(client().layout.windows[W_STATS].closed == stats_closed);
    CHECK(app().quit == 0);
    click(3, 4);
    CHECK(app().quit == 1);
    app().quit = 0;
    client().logout = Logout{};
    client().purse.open = false;
    CHECK(menu_button_count() == 16);
}

TEST_CASE("the Menu: a click on what can be hidden toggles that and nothing else, through the whole mouse path")
{
    modern();
    app().init_done = 1;
    const auto state = [] {
        const Settings &set = client().settings;

        return std::vector<int>{set.pdata.hide, set.hide_trees, set.pdata.show_names, set.pdata.show_proz};
    };

    for (size_t col = 0; col < 4; col++) {
        const ui_rect r = ui_menu_cell((int)col, 3);
        const int x = r.x + r.w / 2, y = r.y + r.h / 2;
        std::vector<int> want = state();

        want[col] = 1 - want[col];
        mouse(x, y, MS_LB_DOWN);
        mouse(x, y, MS_LB_UP);
        CHECK(state() == want);
    }
}

TEST_CASE("mouse: a press on a window belongs to the window, even when its button takes the window away")
{
    PurseScene s(0);
    Layout &l = client().layout;
    const int id = W_STATS;
    const int wx = l.world.x + l.world.w / 2, wy = l.world.y + l.world.h / 2;

    app().init_done = 1;
    for (int n = 0; n < UI_WINDOWS; n++) {
        if (n != id) {
            ui_set_closed(n, true); /* nothing else over the middle of the world */
        }
    }
    ui_set_closed(id, false);
    l.windows[id].x = 0;
    l.windows[id].y = 0;
    ui_place_window(id);

    /* a click on the world reaches it: the cursor is the walking one */
    mouse(wx, wy, MS_LB_DOWN);
    mouse(wx, wy, MS_LB_UP);
    REQUIRE(client().input.cursor_type == CT_WALK);

    /* the window moves under the pointer; its close button takes it away and the release lands on the world */
    l.windows[id].x = wx - 3;
    l.windows[id].y = wy - 3;
    ui_place_window(id);
    const ui_rect c = ui_close_rect(id);
    REQUIRE(ui_can_close(id));
    mouse(c.x + c.w / 2, c.y + c.h / 2, MS_LB_DOWN);
    CHECK(l.windows[id].closed);
    mouse(c.x + c.w / 2, c.y + c.h / 2, MS_LB_UP);
    CHECK(client().input.cursor_type != CT_WALK);

    /* the next press that starts on the world walks again */
    mouse(wx, wy, MS_LB_DOWN);
    mouse(wx, wy, MS_LB_UP);
    CHECK(client().input.cursor_type == CT_WALK);
}

TEST_CASE("the Menu: a right click says what a button does")
{
    PurseScene s(0);

    client().chat = Chat{};
    for (int i = 0; i < menu_button_count(); i++) {
        client().chat.logtext[0][0] = 0;
        button_help(menu_button(i).nr);
        CHECK_MESSAGE(client().chat.logtext[0][0] != 0, menu_button(i).label);
    }
    client().chat.logtext[0][0] = 0;
    button_help(99); /* there is none */
    CHECK(client().chat.logtext[0][0] == 0);
}

TEST_CASE("buttons: a toggle that holds a stray number (a damaged merc.toml: 1 << 24) still turns off and on")
{
    PurseScene s(0);
    auto &pd = client().settings.pdata;

    pd.show_names = 1 << 24;
    pd.hide = -7;
    pd.show_proz = 2;
    button_command(6);
    button_command(5);
    button_command(3);
    CHECK(int(pd.show_names) == 0);
    CHECK(int(pd.hide) == 0);
    CHECK(int(pd.show_proz) == 0);
    button_command(6);
    CHECK(int(pd.show_names) == 1);
}
