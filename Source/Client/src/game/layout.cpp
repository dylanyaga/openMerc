/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"

#include <cmath>
#include "app/app.h"
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/equipment.h"
#include "game/layout.h"
#include "app/client_root.h"

/* the autowalk squares in UI_AUTOWALK (the minimap's box, 256 x 256 at the usual size), each in its direction on
   the view's diagonals: North (top left), East (top right), West (bottom left), South (bottom right); its letter
   is in the corner itself, the square a step along the isometric diagonal (2 across, 1 down) towards the middle
   (autowalk_view.cpp). A bigger or smaller box keeps them in its corners. */
struct ui_rect ui_walk_square(int n)
{
    int s = client().layout.panels[UI_AUTOWALK].w;

    switch (n) {
    case 0:
        return {19, 13, 30, 16};
    case 1:
        return {s - 48, 13, 30, 16};
    case 2:
        return {20, s - 30, 30, 16};
    default:
        return {s - 47, s - 30, 30, 16};
    }
}

/* floor(a / b) for b > 0 */
static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

void ui_iso_tile(int X, int Y, int zoom, int *dx, int *dy)
{
    *dx = floor_div(X + 2 * Y, 2 * zoom);
    *dy = floor_div(X - 2 * Y, 2 * zoom);
}

/*
 * The interface for a w x h canvas: the world on the whole canvas, framed by the navy stone, and the windows
 * (W_* in layout.h) on top of it. Their default places are the classic arrangement: the skills on the left, the
 * minimap below them, equipment, character, backpack and buttons on the right, a wide chat at the bottom.
 * A window the player moved or resized keeps that (its distance to the nearest corner, its size units).
 * What they look like is layout_view.cpp's.
 */

#define RIGHT_W 330        /* the right column */
#define LEFT_W  276        /* attributes, skills, spells, the minimap below them */
#define STATS_W 207        /* the frame's stats table, to its gold edge */
#define WIDE    55         /* the tables as wide as the minimap's frame (262) */
#define BASEW   36         /* the extra cell for the base value "(40)" */
#define MAP_BOX 262        /* the minimap at 2x (256) in its frame */
#define TITLE_H UI_TITLE_H /* a section's title bar */
#define SECTION 34         /* a table's closing line, a gap, a title bar (before skills, spells) */
#define CHAR_W                                                                                                         \
    (RIGHT_W - 4 - 2 * 37 -                                                                                            \
     2) /* 1 px of space on each side of it */ /* the character between the two equipment columns */
#define SPELL_W       UI_SPELL_W
#define SPELL_H       UI_SPELL_H
#define SLOT          UI_SLOT
#define HOTKEYS_MIN_W 115 /* the hotkeys window: room for its title and three title buttons */
/* the Menu: as wide as the other windows of the right column. A heading, then four buttons, 5 in from the edge (2 of
   border, 3 of stone); its rows stand in four groups (0-1, 2, 3, 4) */
#define MENU_W      (RIGHT_W - 4)
#define MENU_CELL_W 55 /* a button and the 3 pixels to the next */
#define MENU_ROW_H  16 /* a row of buttons and the 2 pixels to the next */
#define MENU_GROUP  4  /* so much more between two groups */
#define MENU_ROWS   5
#define MENU_H      (MENU_ROWS * MENU_ROW_H + 3 * MENU_GROUP + 6) /* 2 of border and 2 of stone above and below */

int ui_window_of(int panel)
{
    switch (panel) {
    case UI_STATS:
        return W_STATS;
    case UI_MINIMAP:
    case UI_AUTOWALK:
        return W_MAP;
    case UI_SPELLS:
        return W_SPELLS;
    case UI_WORN:
    case UI_CHAR:
    case UI_VITALS:
    case UI_INFO:
        return W_CHAR;
    case UI_INV:
    case UI_PURSE:
        return W_BACKPACK;
    case UI_HOTKEYS:
        return W_HOTKEYS;
    case UI_QUESTS:
        return W_QUESTS;
    case UI_MENU:
        return W_MENU;
    case UI_LOG:
    case UI_LOGSCROLL:
        return W_CHAT;
    default:
        return -1; /* the shop and the purse's window open over the world */
    }
}

static void ui_fit_skills_in(Layout &l)
{
    l.skill_rows = min(l.skill_count, l.skill_cap);
}

/* the backpack's slots shown at once never need more than the 40 there are */
static void fit_backpack(Layout &l)
{
    l.inv_cols = max(4, min(10, l.inv_cols));
    l.inv_rows = max(1, min(UI_INV_SLOTS / l.inv_cols, l.inv_rows));
    if (l.inv_cols * l.inv_rows >= UI_INV_SLOTS) {
        client().screen.inv_pos = 0;
    } else if (client().screen.inv_pos > (unsigned)(UI_INV_SLOTS - l.inv_cols * l.inv_rows)) {
        client().screen.inv_pos = UI_INV_SLOTS - l.inv_cols * l.inv_rows;
    }
}

/* the spell rows that may show on a canvas h high: the character's window gives way to them by sitting over them */
static int spell_rows_cap(int h)
{
    return max(1, (h - 100 - TITLE_H - 2 - 8 - 575) / SPELL_H);
}

/* where the character's window starts, below the spells' */
static int character_y(int h)
{
    return 4 + TITLE_H + 2 + min(UI_SPELL_ROWS, spell_rows_cap(h)) * SPELL_H + 4 + 8;
}

/*
 * One window: its name in layout.toml, its title, the numbers its size comes from, and what is its own about it.
 *   arrange: its size and its panels' places from w.x, w.y and those numbers (which it keeps within bounds)
 *   home:    where it stands on a canvas w x h until the player moves it (its size is known by then)
 *   start:   the numbers it starts with on such a canvas; none for a window of one size
 *   resize:  the numbers for the size its grip asks for; none = it has no grip
 */
struct WindowKind {
    const char *name;
    const char *title;
    int Layout::*units[2];
    void (*arrange)(Layout &l, UiWindow &w, int body);
    ui_point (*home)(const UiWindow &win, int w, int h);
    void (*start)(Layout &l, int w, int h);
    void (*resize)(Layout &l, int want_w, int want_h);
};

static const WindowKind window_kinds[UI_WINDOWS] = {
        /* W_STATS: the tables and the title bars are equally wide; the grip changes the skill rows */
        {"stats",
         "ATTRIBUTES",
         {&Layout::skill_cap},
         [](Layout &l, UiWindow &w, int body) {
             ui_rect &p = l.panels[UI_STATS];

             l.skill_cap = max(3, min(UI_SKILLS, l.skill_cap));
             w.title_w = UI_STATS_TABLE_W;
             p = {w.x, body + 2, w.title_w + (l.skill_rows < l.skill_count ? 13 : 0), /* with the scroll bar */
                  ui_row_top(8 + l.skill_rows) + 14};                                 /* down to Update */
             w.w = p.w;
             w.h = TITLE_H + 2 + p.h + 2;
         },
         [](const UiWindow &, int, int) { return ui_point{6, 6}; },
         [](Layout &l, int, int h) { l.skill_cap = (h - MAP_BOX - 266) / 14; },
         [](Layout &l, int, int want_h) { /* the worst case: both gaps (skills, spells) and Update */
                                          l.skill_cap =
                                                  max(4, (want_h - TITLE_H - 4 - (2 + 8 * 14 + 2 * SECTION + 14)) / 14);
                                          ui_fit_skills_in(l);
         }},
        /* W_MAP: the compass is drawn over the map; the grip goes in whole steps */
        {"map",
         "MAP",
         {&Layout::map_size},
         [](Layout &l, UiWindow &w, int body) {
             l.map_size = max(UI_MAP_STEP, min(UI_MAP_MAX * UI_MAP_STEP, l.map_size / UI_MAP_STEP * UI_MAP_STEP));
             l.panels[UI_MINIMAP] = l.panels[UI_AUTOWALK] = {w.x + 4, body + 7, l.map_size, l.map_size};
             w.title_w = w.w = l.map_size + 8;
             w.h = TITLE_H + 4 + l.map_size + 6;
         },
         [](const UiWindow &, int, int h) { return ui_point{6, h - 292}; },
         [](Layout &l, int, int) { l.map_size = 2 * UI_MAP_STEP; },
         [](Layout &l, int want_w, int) { l.map_size = want_w - 8 + UI_MAP_STEP / 2; }},
        /* W_SPELLS */
        {"spells",
         "ACTIVE SPELLS",
         {},
         [](Layout &l, UiWindow &w, int body) {
             w.title_w = w.w = RIGHT_W - 4;
             l.panels[UI_SPELLS] = {w.x, body + 2, w.w, l.right_spell_rows * SPELL_H + 4};
             w.h = TITLE_H + 2 + l.panels[UI_SPELLS].h;
         },
         [](const UiWindow &, int w, int) { return ui_point{w - RIGHT_W + 2, 4}; },
         nullptr,
         nullptr},
        /* W_CHAR */
        {"character",
         "CHARACTER",
         {},
         [](Layout &l, UiWindow &w, int body) {
             w.title_w = w.w = RIGHT_W - 4;
             l.panels[UI_WORN] = {w.x, body + 2, w.w, 212};
             l.panels[UI_CHAR] = {w.x + 38, body + 2, CHAR_W, 212};
             l.panels[UI_VITALS] = {w.x, body + 2 + 214, 158, 42};
             l.panels[UI_INFO] = {w.x + 166, body + 2 + 215, 158, 45};
             w.h = TITLE_H + 2 + 215 + 45 + 2;
         },
         [](const UiWindow &, int w, int h) { return ui_point{w - RIGHT_W + 2, character_y(h)}; },
         nullptr,
         nullptr},
        /* W_BACKPACK: a row of stone round the grid, the purse below it; the grip changes the slots shown */
        {"backpack",
         "BACKPACK",
         {&Layout::inv_cols, &Layout::inv_rows},
         [](Layout &l, UiWindow &w, int body) {
             fit_backpack(l);
             const int grid_w = l.inv_cols * SLOT + 3;

             w.title_w = w.w = max(l.inv_cols * SLOT + 46, 210);
             l.panels[UI_INV] = {w.x + (w.w - grid_w) / 2 + 2, body + 5, grid_w, l.inv_rows * SLOT + 2};
             l.panels[UI_PURSE] = {w.x, body + 8 + l.inv_rows * SLOT, w.w, 32};
             w.h = TITLE_H + l.inv_rows * SLOT + 8 + 32;
         },
         [](const UiWindow &, int w, int h) { return ui_point{w - RIGHT_W + 2, character_y(h) + 288}; },
         [](Layout &l, int, int) {
             l.inv_cols = 8;
             l.inv_rows = 5;
         },
         [](Layout &l, int want_w, int want_h) {
             l.inv_cols = (want_w - 46) / SLOT;
             l.inv_rows = (want_h - TITLE_H - 40) / SLOT;
         }},
        /* W_HOTKEYS: above the chat's right end, over the world; the buttons flow into the width */
        {"hotkeys",
         "HOTKEYS",
         {&Layout::hotkey_cols},
         [](Layout &l, UiWindow &w, int body) {
             l.hotkey_cols = max(1, min(UI_HOTKEY_COUNT, l.hotkey_cols));
             const int cols = l.hotkey_cols, rows = (UI_HOTKEY_COUNT + cols - 1) / cols;
             const int h = rows * UI_HOTKEY_H + 6; /* 2 of border and 2 of stone, the gap between two rows */

             w.w = max(cols * UI_HOTKEY_W + 8, HOTKEYS_MIN_W); /* 2 of border and 4 of stone, the gap between two */
             w.w += (w.w - (cols * UI_HOTKEY_W - 4)) % 2;      /* the same stone left and right of the slots */
             w.title_w = w.w;
             l.panels[UI_HOTKEYS] = {w.x, body + 2, w.w, h};
             w.h = TITLE_H + 2 + h;
         },
         [](const UiWindow &win, int w, int h) { return ui_point{w - RIGHT_W - win.w - 6, h - 292 - win.h - 6}; },
         [](Layout &l, int, int) { l.hotkey_cols = 4; },
         [](Layout &l, int want_w, int) { l.hotkey_cols = (want_w - 7) / UI_HOTKEY_W; }},
        /* W_CHAT: as wide as it is drawn, whole lines high */
        {"chat",
         "CHAT",
         {&Layout::chat_w, &Layout::log_lines},
         [](Layout &l, UiWindow &w, int body) {
             l.log_lines = max(4, min(60, l.log_lines));
             l.chat_w = max(200, min(l.canvas_w, l.chat_w));
             const int h = l.log_lines * 10 + 22;

             w.title_w = w.w = l.chat_w;
             l.panels[UI_LOG] = {w.x, body + 4, w.w, h};
             l.log_cols = min(UI_LOG_WIDTH - 1, (w.w - 8 - 17) / 6); /* room for the scroll bar */
             l.panels[UI_LOGSCROLL] = {w.x + w.w - 17, body + 6, 15, h - 16};
             w.h = TITLE_H + 4 + h;
         },
         [](const UiWindow &, int, int h) { return ui_point{LEFT_W, h - 292}; },
         [](Layout &l, int w, int) {
             l.log_lines = (MAP_BOX - 21) / 10;
             l.chat_w = w - RIGHT_W - LEFT_W;
         },
         [](Layout &l, int want_w, int want_h) {
             l.chat_w = want_w;
             l.log_lines = (want_h - TITLE_H - 4 - 22) / 10;
         }},
        /* W_QUESTS: beside the character's column, over the world */
        {"quests",
         "QUESTS",
         {&Layout::quest_w, &Layout::quest_rows},
         [](Layout &l, UiWindow &w, int body) {
             l.quest_rows = max(4, min(60, l.quest_rows));
             l.quest_w = max(160, min(420, l.quest_w));
             w.title_w = w.w = l.quest_w;
             l.panels[UI_QUESTS] = {w.x, body + 2, w.w, l.quest_rows * QUEST_ROW_H + 8};
             w.h = TITLE_H + 2 + l.panels[UI_QUESTS].h;
         },
         [](const UiWindow &win, int w, int) { return ui_point{w - RIGHT_W - win.w - 6, 4}; },
         [](Layout &l, int, int) {
             l.quest_w = 240;
             l.quest_rows = 16;
         },
         [](Layout &l, int want_w, int want_h) {
             l.quest_w = want_w;
             l.quest_rows = (want_h - TITLE_H - 10) / QUEST_ROW_H;
         }},
        /* W_MENU: the bottom right corner */
        {"menu",
         "MENU",
         {},
         [](Layout &l, UiWindow &w, int body) {
             w.title_w = w.w = MENU_W;
             l.panels[UI_MENU] = {w.x, body + 2, MENU_W, MENU_H};
             w.h = TITLE_H + 2 + MENU_H;
         },
         [](const UiWindow &win, int w, int h) { return ui_point{w - RIGHT_W + 2, h - 6 - win.h}; },
         nullptr,
         nullptr},
};

const char *ui_window_name(int id)
{
    return window_kinds[id].name;
}

const char *ui_window_title(int id)
{
    return window_kinds[id].title;
}

bool ui_can_resize(int id)
{
    return window_kinds[id].resize != nullptr;
}

int *ui_window_unit(Layout &l, int id, int which)
{
    int Layout::*unit = window_kinds[id].units[which];

    return unit ? &(l.*unit) : nullptr;
}

/* a window's size and its members' places from its own place and units */
void ui_place_window(int id)
{
    Layout &l = client().layout;
    UiWindow &w = l.windows[id];

    window_kinds[id].arrange(l, w, w.y + TITLE_H);
    if (w.minimized) { /* only the title bar is left */
        w.h = TITLE_H;
    }
    if (w.minimized || w.closed) { /* no panel of the window takes a click */
        for (int p = 0; p < UI_PANELS; p++) {
            if (ui_window_of(p) == id) {
                l.panels[p] = {0, 0, 0, 0};
            }
        }
    }
}

void ui_anchor(int id)
{
    Layout &l = client().layout;
    UiWindow &w = l.windows[id];
    int right = l.canvas_w - (w.x + w.w), bottom = l.canvas_h - (w.y + w.h);

    w.corner = (right < w.x ? 1 : 0) | (bottom < w.y ? 2 : 0);
    w.off_x = w.corner & 1 ? right : w.x;
    w.off_y = w.corner & 2 ? bottom : w.y;
    w.moved = true;
}

void ui_move_window(int id, int x, int y)
{
    Layout &l = client().layout;
    UiWindow &w = l.windows[id];

    w.x = max(0, min(x, l.canvas_w - w.w));
    w.y = max(0, min(y, l.canvas_h - w.h));
    ui_place_window(id);
}

void ui_resize_to(int id, int want_w, int want_h)
{
    Layout &l = client().layout;
    UiWindow &w = l.windows[id];

    if (!ui_can_resize(id)) {
        return;
    }
    w.sized = true;
    window_kinds[id].resize(l, want_w, want_h);
    ui_place_window(id);
    ui_move_window(id, w.x, w.y); /* still on the canvas */
    if (w.moved) {
        ui_anchor(id);
    }
}

void ui_reset_window(int id)
{
    Layout &l = client().layout;

    l.windows[id].moved = false;
    l.windows[id].sized = false;
    l.windows[id].minimized = false;
    layout_modern(l.canvas_w, l.canvas_h);
}

int ui_window_at(int x, int y)
{
    const Layout &l = client().layout;

    for (int n = UI_WINDOWS - 1; n >= 0; n--) { /* the stack runs back to front */
        const UiWindow &w = l.windows[l.stack[n]];
        if (w.w && !w.closed && ui_rect{w.x, w.y, w.w, w.h}.has(x, y)) {
            return l.stack[n];
        }
    }
    return -1;
}

void ui_raise(int id)
{
    Layout &l = client().layout;
    int at = 0;

    while (at < UI_WINDOWS - 1 && l.stack[at] != id) {
        at++;
    }
    for (; at < UI_WINDOWS - 1; at++) {
        l.stack[at] = l.stack[at + 1];
    }
    l.stack[UI_WINDOWS - 1] = id;
}

struct ui_rect ui_title_rect(int id)
{
    const UiWindow &w = client().layout.windows[id];

    return {w.x, w.y, w.title_w, TITLE_H};
}

struct ui_rect ui_padlock_rect(int id)
{
    const UiWindow &w = client().layout.windows[id];

    return {w.x + w.title_w - 17, w.y + 5, 12, 13};
}

bool ui_can_close(int id)
{
    return id != W_MENU;
}

struct ui_rect ui_minimize_rect(int id)
{
    const UiWindow &w = client().layout.windows[id];

    return {w.x + w.title_w - (ui_can_close(id) ? 49 : 33), w.y + 5, 12, 13};
}

struct ui_rect ui_close_rect(int id)
{
    const UiWindow &w = client().layout.windows[id];

    return {w.x + w.title_w - 33, w.y + 5, 12, 13};
}

/* shows or hides a window: it keeps its place, size and rolled-up state; shown, it comes to the front */
void ui_set_closed(int id, bool closed)
{
    Layout &l = client().layout;
    UiWindow &w = l.windows[id];

    if (closed && !ui_can_close(id)) {
        return;
    }
    w.closed = closed;
    ui_place_window(id);
    if (!closed) {
        ui_raise(id);
    }
    ui_anchor(id); /* a window the player has touched keeps its place from now on */
    l.dirty = true;
}

struct ui_rect ui_hotkey_rect(int n)
{
    const Layout &l = client().layout;
    const int cols = max(1, l.hotkey_cols);

    const ui_rect &p = l.panels[UI_HOTKEYS];
    const int grid_w = cols * UI_HOTKEY_W - 4; /* the slots' own width, the same stone either side of them */

    return {p.x + (p.w - grid_w) / 2 + (n % cols) * UI_HOTKEY_W, p.y + 4 + (n / cols) * UI_HOTKEY_H, 45, 14};
}

struct ui_rect ui_backpack_bar(void)
{
    const Layout &l = client().layout;

    if (l.inv_cols * l.inv_rows >= UI_INV_SLOTS || l.inv_rows < 2) {
        return {0, 0, 0, 0};
    }
    return {l.panels[UI_INV].x + l.inv_cols * SLOT - 1, l.panels[UI_INV].y, 15, l.inv_rows * SLOT + 2};
}

int ui_hotkey_at(int x, int y)
{
    if (!client().layout.panels[UI_HOTKEYS].w) {
        return -1;
    }
    for (int n = 0; n < UI_HOTKEY_COUNT; n++) {
        if (ui_hotkey_rect(n).has(x, y)) {
            return n;
        }
    }
    return -1;
}

struct ui_rect ui_menu_button_rect(int n)
{
    return ui_menu_cell(n % 4, n / 4);
}

struct ui_rect ui_menu_cell(int col, int row)
{
    const ui_rect &p = client().layout.panels[UI_MENU];

    return {p.x + p.w - 2 - (4 - col) * MENU_CELL_W, p.y + 4 + row * MENU_ROW_H + max(0, row - 1) * MENU_GROUP,
            MENU_CELL_W - 3, MENU_ROW_H - 2};
}

struct ui_point ui_menu_heading(int row)
{
    return {client().layout.panels[UI_MENU].x + 8, ui_menu_cell(0, row).y + 3};
}

struct ui_rect ui_grip_rect(int id)
{
    const UiWindow &w = client().layout.windows[id];

    return {w.x + w.w - 12, w.y + w.h - 12, 12, 12};
}

void layout_modern(int w, int h)
{
    Layout &l = client().layout;
    int n;

    l.canvas_w = w;
    l.canvas_h = h;
    l.stat_wide = WIDE;
    l.stat_base = BASEW;

    /* the portrait, the bars and the equipment inside the character's window */
    l.cg = (struct ui_char_geo){{2, RIGHT_W - 4 - 37 + 2}, 2,   60, 16, 2,  0, CHAR_W, 4, 146, 157, CHAR_W - 34, 2,
                                (CHAR_W - 200) / 2,        172, 12, 8,  200};
    /* the spells' window is always the same height (so the panels do not jump about as spells come and go) */
    l.right_spell_cap = spell_rows_cap(h);
    l.right_spell_rows = min(UI_SPELL_ROWS, l.right_spell_cap);
    for (n = 0; n < UI_WINDOWS; n++) {
        if (window_kinds[n].start && !l.windows[n].sized) {
            window_kinds[n].start(l, w, h);
        }
    }
    if (!l.skill_count) { /* before the first frame: a list as long as it may be */
        l.skill_count = l.skills_learned = l.skill_cap;
    }
    ui_fit_skills_in(l);

    /* sizes first (a window anchored to the right or bottom needs its own), then the places */
    for (n = 0; n < UI_WINDOWS; n++) {
        ui_place_window(n);
    }
    for (n = 0; n < UI_WINDOWS; n++) {
        UiWindow &win = l.windows[n];

        ui_point at = window_kinds[n].home(win, w, h);

        if (win.moved) {
            at.x = win.corner & 1 ? w - win.w - win.off_x : win.off_x;
            at.y = win.corner & 2 ? h - win.h - win.off_y : win.off_y;
        }
        ui_move_window(n, at.x, at.y);
    }

    /* the world: the whole canvas, its diamond of tiles in the middle both ways: the diamond's middle (the player's
       tile) is 8 pixels above view_y (view_mask in gpu_renderer.cpp places the diamond's corners) */
    l.world = (struct ui_rect){0, 0, w, h};
    l.view_x = w / 2 - MODEX / 2;
    l.view_y = h / 2 + 8;
    l.view_top = 0;
    l.map_x0 = VIEW_MARGIN; /* the whole window takes clicks, first and last tile; the margin is not shown */
    l.map_x1 = TILEX - VIEW_MARGIN - 1;
    l.map_y0 = VIEW_MARGIN;
    l.map_y1 = TILEY - VIEW_MARGIN - 1;

    /* a window (the purse's) in the middle of the world */
    l.panels[UI_DIALOG] =
            (struct ui_rect){l.world.x + (l.world.w - 280) / 2, l.world.y + (l.world.h - 124) / 2, 280, 124};

    /* a shop opens over the world, in its middle (the original's place) */
    l.panels[UI_SHOP] =
            (struct ui_rect){l.world.x + (l.world.w - 296) / 2, l.world.y + (l.world.h - 310) / 2, 296, 310};
    client().quest_page.place();
}

/* the skill list shows the learned skills (skill_order is sorted with them
   first) and grows with them; it scrolls only when they don't all fit */
void ui_fit_skills(int learned, int spells)
{
    Layout &l = client().layout;

    l.skill_count = learned;
    l.skills_learned = learned - spells;
    ui_fit_skills_in(l);
    ui_place_window(W_STATS);
}

int ui_equip_place(int x, int y)
{
    for (int n = 0; n < EQUIP_PLACES; n++) {
        const ui_rect r = ui_equip_rect(n);

        if (x >= r.x - 1 && x < r.x + 34 && y >= r.y - 1 && y < r.y + 34) {
            return n;
        }
    }
    return -1;
}

struct ui_rect ui_equip_rect(int n)
{
    const Layout &l = client().layout;

    return {l.panels[UI_WORN].x + l.cg.worn_x[n % 2], l.panels[UI_WORN].y + l.cg.worn_y0 + n / 2 * 35, 32, 32};
}

/* skill rows shown that are skills (the rest are spells) */
int ui_skill_rows_shown(void)
{
    return max(0, min(client().layout.skill_rows, client().layout.skills_learned - (int)client().screen.skill_pos));
}

int ui_row_top(int row)
{
    int top = 2 + row * 14;

    if (row < 8) {
        return top;
    }
    top += SECTION; /* the skills' title */
    if (row - 8 >= ui_skill_rows_shown() && ui_skill_rows_shown() < client().layout.skill_rows) {
        top += SECTION; /* a spell row, or Update after the spells */
    }
    return top;
}

/* the skill list's scroll bar: from the first skill table's top line to the line above Update, so as tall as the
   tables (and their gaps) */
int ui_stats_bar_h(void)
{
    return ui_row_top(8 + client().layout.skill_rows) - ui_row_top(8) + 2;
}

/* the bar's arrow buttons: 36 high, less in a short list so the track keeps room for the slider */
int ui_stats_bar_button(void)
{
    return max(20, min(36, (ui_stats_bar_h() - 13) / 2));
}

int ui_row_at(int y)
{
    int row;

    for (row = 0; row <= 8 + client().layout.skill_rows; row++) {
        if (y >= ui_row_top(row) && y < ui_row_top(row) + 14) {
            return row;
        }
    }
    return -1;
}

/* the canvas for a window of ww x wh pixels: the scale that keeps it near
   1920x1080 (whole numbers only, so the pixels stay sharp) */
void ui_canvas_for_window(int ww, int wh, int *cw, int *ch)
{
    int scale = max(1, (wh + 540) / 1080);

    while (scale > 1 && (ww / scale < UI_MIN_W || wh / scale < UI_MIN_H)) {
        scale--;
    }
    *cw = max(UI_MIN_W, ww / scale);
    *ch = max(UI_MIN_H, wh / scale);
}

int ui_inside(int p, int x, int y)
{
    return client().layout.panels[p].has(x, y);
}

/* over a panel's picture (the world is everything else) */
int ui_over_panel(int x, int y)
{
    Layout &l = client().layout;
    int p;

    for (p = 0; p < UI_PANELS; p++) {
        /* not the shop (over the world, checked before) nor the purse's
           window (its place is kept while closed; open, it takes all input) */
        if (p != UI_SHOP && p != UI_DIALOG && ui_inside(p, x, y)) {
            return 1;
        }
    }
    if (ui_window_at(x, y) >= 0) {
        return 1;
    }
    return !l.world.has(x, y);
}

void ui_zoom_centre(int *cx, int *cy)
{
    *cx = client().layout.world.x + client().layout.world.w / 2;
    *cy = client().layout.view_y - 8;
}

float ui_next_zoom(float zoom, int dir)
{
    /* whole numbers and a half: a source pixel covers a whole number of screen pixels (or, at a half, two
       neighbours merge), so nothing shimmers; in-between sizes did */
    static const float steps[] = {0.5f, 1.0f, 2.0f, 3.0f};
    const int n = (int)(sizeof(steps) / sizeof(steps[0]));
    int at = 0;

    for (int i = 0; i < n; i++) { /* the step nearest to where it is now */
        if (std::fabs(steps[i] - zoom) < std::fabs(steps[at] - zoom)) {
            at = i;
        }
    }
    at = at + dir;
    return steps[at < 0 ? 0 : at >= n ? n - 1 : at];
}

int ui_in_world(int x, int y)
{
    return client().layout.world.has(x, y) && !ui_over_panel(x, y);
}
