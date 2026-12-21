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
 * Every panel's picture comes from the classic frame (ui_draw_window).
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
#define SLOT          35  /* a backpack slot */
#define HOTKEYS_MIN_W 115 /* the hotkeys window: room for its title and three title buttons */
#define MENU_W        215 /* four 49 pixel buttons a row, 3 apart, 5 in from each edge: 2 of border, 3 of stone */
#define MENU_H        74  /* the menu panel: two rows of window buttons, two of speed and option buttons */

const UiWindowInfo ui_window_info[UI_WINDOWS] = {{"stats", "ATTRIBUTES", Resize::Rows},
                                                 {"map", "MAP", Resize::Steps},
                                                 {"spells", "ACTIVE SPELLS", Resize::None},
                                                 {"character", "CHARACTER", Resize::None},
                                                 {"backpack", "BACKPACK", Resize::Grid},
                                                 {"hotkeys", "HOTKEYS", Resize::Flow},
                                                 {"chat", "CHAT", Resize::Free},
                                                 {"menu", "MENU", Resize::None}};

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
    case UI_MONEY:
        return W_BACKPACK;
    case UI_HOTKEYS:
        return W_HOTKEYS;
    case UI_MENU:
        return W_MENU;
    case UI_LOG:
    case UI_LOGSCROLL:
        return W_CHAT;
    default:
        return -1; /* the shop and the purse's window open over the world */
    }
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

/* a window's size and its members' places from its own place and units */
void ui_place_window(int id)
{
    Layout &l = client().layout;
    UiWindow &w = l.windows[id];
    int x = w.x, y = w.y, body = y + TITLE_H;

    switch (id) {
    case W_STATS:
        l.panels[UI_STATS].x = x; /* the tables and the title bars are equally wide */
        l.panels[UI_STATS].y = body + 2;
        l.panels[UI_STATS].w =
                STATS_W + WIDE + BASEW + (l.skill_rows < l.skill_count ? 13 : 0); /* with the scroll bar */
        l.panels[UI_STATS].h = ui_row_top(8 + l.skill_rows) + 14;                 /* down to Update */
        w.title_w = STATS_W + WIDE + BASEW;
        w.w = l.panels[UI_STATS].w;
        w.h = TITLE_H + 2 + l.panels[UI_STATS].h + 2;
        break;
    case W_MAP:
        l.map_size = max(UI_MAP_STEP, min(UI_MAP_MAX * UI_MAP_STEP, l.map_size / UI_MAP_STEP * UI_MAP_STEP));
        l.panels[UI_MINIMAP] = (struct ui_rect){x + 4, body + 7, l.map_size, l.map_size};
        l.panels[UI_AUTOWALK] = l.panels[UI_MINIMAP]; /* the compass is drawn over the map */
        w.title_w = w.w = l.map_size + 8;
        w.h = TITLE_H + 4 + l.map_size + 6;
        break;
    case W_SPELLS:
        l.panels[UI_SPELLS] = (struct ui_rect){x, body + 2, RIGHT_W - 4,
                                               l.right_spell_rows * SPELL_H + 4}; /* as wide as its title bar */
        w.title_w = w.w = RIGHT_W - 4;
        w.h = TITLE_H + 2 + l.panels[UI_SPELLS].h;
        break;
    case W_CHAR:
        l.panels[UI_WORN] = (struct ui_rect){x, body + 2, RIGHT_W - 4, 212}; /* as wide as the title bar */
        l.panels[UI_CHAR] = (struct ui_rect){x + 38, body + 2, CHAR_W, 212};
        l.panels[UI_VITALS] = (struct ui_rect){x, body + 2 + 214, 158, 42};
        l.panels[UI_INFO] = (struct ui_rect){x + 166, body + 2 + 215, 158, 45};
        w.title_w = w.w = RIGHT_W - 4;
        w.h = TITLE_H + 2 + 215 + 45 + 2;
        break;
    case W_BACKPACK: {
        int box_w;

        fit_backpack(l);
        w.title_w = w.w = max(l.inv_cols * SLOT + 46, 210);
        box_w = w.w; /* the box is as wide as the title bar */
        l.panels[UI_INV] =
                (struct ui_rect){x + (box_w - (l.inv_cols * SLOT + 3)) / 2 + 2, body + 5, l.inv_cols * SLOT + 3,
                                 l.inv_rows * SLOT + 2}; /* a row of stone round the grid */
        l.panels[UI_PURSE] = (struct ui_rect){x, body + 8 + l.inv_rows * SLOT, box_w, 32};
        w.h = TITLE_H + l.inv_rows * SLOT + 8 + 32;
        break;
    }
    case W_HOTKEYS: {
        int cols, rows, pw, ph;

        l.hotkey_cols = max(1, min(UI_HOTKEY_COUNT, l.hotkey_cols));
        cols = l.hotkey_cols;
        rows = (UI_HOTKEY_COUNT + cols - 1) / cols;
        pw = cols * UI_HOTKEY_W + 8;  /* 2 of border and 4 of stone, the gap between two slots, either side */
        ph = rows * UI_HOTKEY_H + 6;  /* 2 of border and 2 of stone, the gap between two rows, above and below */
        w.w = max(pw, HOTKEYS_MIN_W); /* the title bar holds three buttons */
        w.w += (w.w - (cols * UI_HOTKEY_W - 4)) % 2; /* the same stone left and right of the slots */
        w.title_w = w.w;
        l.panels[UI_HOTKEYS] = (struct ui_rect){x, body + 2, w.w, ph}; /* as wide as its title bar */
        w.h = TITLE_H + 2 + ph;
        break;
    }
    case W_MENU:
        l.panels[UI_MENU] = (struct ui_rect){x, body + 2, MENU_W, MENU_H}; /* as wide as its title bar */
        w.title_w = w.w = MENU_W;
        w.h = TITLE_H + 2 + MENU_H;
        break;
    case W_CHAT: {
        int log_h;

        l.log_lines = max(4, min(60, l.log_lines));
        log_h = l.log_lines * 10 + 22;
        w.w = max(200, min(l.canvas_w, w.w));
        w.title_w = w.w;
        l.panels[UI_LOG] = (struct ui_rect){x, body + 4, w.w, log_h};
        l.log_cols = min(UI_LOG_WIDTH - 1, (l.panels[UI_LOG].w - 8 - 17) / 6); /* room for the scroll bar */
        l.panels[UI_LOGSCROLL] = (struct ui_rect){x + w.w - 17, l.panels[UI_LOG].y + 2, 15, log_h - 16};
        w.h = TITLE_H + 4 + log_h;
        break;
    }
    }
    if (w.minimized) { /* only the title bar is left */
        w.h = TITLE_H;
    }
    if (w.minimized || w.closed) { /* no panel of the window takes a click */
        for (int p = 0; p < UI_PANELS; p++) {
            if (ui_window_of(p) == id) {
                l.panels[p] = (struct ui_rect){0, 0, 0, 0};
            }
        }
    }
}

/* the spell rows that may show on a canvas h high: the character's window gives way to them by sitting over them */
static int spell_rows_cap(int h)
{
    return max(1, (h - 100 - TITLE_H - 2 - 8 - 575) / SPELL_H);
}

/* the window's place when the player has not put it anywhere */
static void default_place(int id, int w, int h, int *x, int *y)
{
    int x0 = w - RIGHT_W;
    int reserve = min(UI_SPELL_ROWS, spell_rows_cap(h)); /* spell rows the character's window leaves room for */
    int char_y = 4 + TITLE_H + 2 + reserve * SPELL_H + 4 + 8;

    switch (id) {
    case W_STATS:
        *x = 6, *y = 6;
        break;
    case W_MAP:
        *x = 6, *y = h - 292;
        break;
    case W_CHAT:
        *x = LEFT_W, *y = h - 292;
        break;
    case W_SPELLS:
        *x = x0 + 2, *y = 4;
        break;
    case W_CHAR:
        *x = x0 + 2, *y = char_y;
        break;
    case W_BACKPACK:
        *x = x0 + 2, *y = char_y + 288;
        break;
    case W_MENU:
        *x = w - client().layout.windows[W_MENU].w - 6, *y = h - 6 - client().layout.windows[W_MENU].h;
        break;
    default: /* W_HOTKEYS: above the chat's right end, over the world */
        *x = x0 - client().layout.windows[W_HOTKEYS].w - 6, *y = h - 292 - client().layout.windows[W_HOTKEYS].h - 6;
        break;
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

static void clamp_to_canvas(Layout &l, UiWindow &w)
{
    w.x = max(0, min(w.x, l.canvas_w - w.w));
    w.y = max(0, min(w.y, l.canvas_h - w.h));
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
        if (w.w && !w.closed && x >= w.x && y >= w.y && x < w.x + w.w && y < w.y + w.h) {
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

int ui_hotkey_at(int x, int y)
{
    if (!client().layout.panels[UI_HOTKEYS].w) {
        return -1;
    }
    for (int n = 0; n < UI_HOTKEY_COUNT; n++) {
        const ui_rect r = ui_hotkey_rect(n);

        if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) {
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

    /* 2 of border and 2 of stone above (3 beside: the gap between two buttons) and a gap of 4 more before the speed
       and option buttons */
    return {p.x + 5 + col * 52, p.y + 4 + row * 16 + (row >= 2 ? 4 : 0), 49, 14};
}

struct ui_rect ui_grip_rect(int id)
{
    const UiWindow &w = client().layout.windows[id];

    return {w.x + w.w - 12, w.y + w.h - 12, 12, 12};
}

/* the units the grip's size asks for: whole rows, slots, steps and lines */
void ui_resize_to(int id, int want_w, int want_h)
{
    Layout &l = client().layout;
    UiWindow &w = l.windows[id];

    switch (ui_window_info[id].resize) {
    case Resize::Rows: /* the worst case: both gaps (skills, spells) and Update */
        l.skill_cap = max(4, min(UI_SKILLS, (want_h - TITLE_H - 4 - (2 + 8 * 14 + 2 * SECTION + 14)) / 14));
        break;
    case Resize::Grid:
        l.inv_cols = (want_w - 46) / SLOT;
        l.inv_rows = (want_h - TITLE_H - 40) / SLOT;
        break;
    case Resize::Steps:
        l.map_size = (want_w - 8 + UI_MAP_STEP / 2) / UI_MAP_STEP * UI_MAP_STEP;
        break;
    case Resize::Free:
        w.w = want_w;
        l.log_lines = (want_h - TITLE_H - 4 - 22) / 10;
        break;
    case Resize::Flow:
        l.hotkey_cols = max(1, min(UI_HOTKEY_COUNT, (want_w - 7) / UI_HOTKEY_W));
        break;
    case Resize::None:
        return;
    }
    w.sized = true;
    if (id == W_STATS) {
        ui_fit_skills(l.skill_count, l.skill_count - l.skills_learned);
    }
    ui_place_window(id);
    clamp_to_canvas(l, w);
    ui_place_window(id);
    if (w.moved) {
        ui_anchor(id);
    }
}

/* the sizes the units give when the player has not set them */
static void default_units(Layout &l, int w, int h)
{
    if (!l.windows[W_STATS].sized) {
        l.skill_cap = min(UI_SKILLS, max(1, (h - MAP_BOX - 266) / 14));
    }
    if (!l.windows[W_MAP].sized) {
        l.map_size = 2 * UI_MAP_STEP;
    }
    if (!l.windows[W_BACKPACK].sized) {
        l.inv_cols = 8;
        l.inv_rows = 5;
    }
    if (!l.windows[W_HOTKEYS].sized) {
        l.hotkey_cols = 4;
    }
    if (!l.windows[W_CHAT].sized) {
        l.log_lines = (MAP_BOX - 21) / 10;
        l.windows[W_CHAT].w = w - RIGHT_W - LEFT_W;
    }
}

static void ui_fit_skills_in(Layout &l)
{
    l.skill_rows = min(l.skill_count, l.skill_cap);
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
    /* the purse replaces the coin buttons and the money under the character */
    l.panels[UI_MONEY] = (struct ui_rect){0, 0, 0, 0};
    /* the spells' window is always the same height (so the panels do not jump about as spells come and go) */
    l.right_spell_cap = spell_rows_cap(h);
    l.right_spell_rows = min(UI_SPELL_ROWS, l.right_spell_cap);
    default_units(l, w, h);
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

        if (win.moved) {
            win.x = win.corner & 1 ? w - win.w - win.off_x : win.off_x;
            win.y = win.corner & 2 ? h - win.h - win.off_y : win.off_y;
        } else {
            default_place(n, w, h, &win.x, &win.y);
        }
        clamp_to_canvas(l, win);
        ui_place_window(n);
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

int ui_worn_slot(int x, int y, int *tx, int *ty)
{
    Layout &l = client().layout;
    int px = x - l.panels[UI_WORN].x, py = y - l.panels[UI_WORN].y, c;

    for (c = 0; c < 2; c++) { /* a column on each side of the character */
        int lx = px - l.cg.worn_x[c] + 1, ly = py - l.cg.worn_y0 + 1;

        if (lx >= 0 && lx < 35 && ly >= 0 && ly < 6 * 35) {
            *tx = c;
            *ty = ly / 35;
            return 1;
        }
    }
    return 0;
}

/* skill rows shown that are skills (the rest are spells) */
static int skill_rows_shown(void)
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
    if (row - 8 >= skill_rows_shown() && skill_rows_shown() < client().layout.skill_rows) {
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
    Layout &l = client().layout;
    return x >= l.panels[p].x && y >= l.panels[p].y && x < l.panels[p].x + l.panels[p].w &&
           y < l.panels[p].y + l.panels[p].h;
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
    return !(x >= l.world.x && y >= l.world.y && x < l.world.x + l.world.w && y < l.world.y + l.world.h);
}

/* ---- the panels' pictures, drawn from the stone and the gold lines ---- */

/* the interface's gold lines and its stone: the one place that asks for them */
static void gold(Border edge, int x, int y, int w, int h)
{
    app().renderer->border_rect(edge, x, y, w, h);
}

static void fill_stone(Stone kind, int x, int y, int w, int h)
{
    app().renderer->stone_rect(kind, x, y, w, h);
}

/* the interface's text: a line in a style (colour, size, opacity: gfx/render.h) */
void ui_text(int x, int y, int font, const TextStyle &style, const char *text)
{
    app().renderer->styled_text(x, y, font, style, text);
}

static void fill(int x, int y, int w, int h, color_t col)
{
    app().renderer->fillrect(x, y, w, h, col);
}

void ui_title(int x, int y, int w, const char *text)
{
    ui_draw_box(x, y, w, TITLE_H);
    ui_text(x + 8, y + 7, 1, TextStyle(), text);
}

/* a title bar over the stats' tables, at the window's left edge */
static void title(int y, const char *text)
{
    char head[48];

    snprintf(head, sizeof head, "%-17sBase Mod", text); /* the headings sit over the two number columns */
    ui_title(client().layout.windows[W_STATS].x, y, STATS_W + WIDE + BASEW, head);
}

/* the stats tables' columns (panel x of each 2 px divider): names | base |
   modified | + | - | cost */
static const int STATS_DIVIDERS[5] = {106, 132, 168, 181, 194};
#define STATS_TOTAL_W (STATS_W + WIDE + BASEW)

/* the empty slots' names: the frame's old muted gold, centred in the box x/y/w/h, dy lower than its middle */
static void label(int x, int y, int w, int h, int dy, const char *text)
{
    TextStyle gold_text;

    gold_text.color = rgb(180, 160, 62);
    ui_text(x + (w - 6 * (int)strlen(text)) / 2, y + (h - 8) / 2 + dy, 1, gold_text, text);
}

/* a table of rows h high, w wide, at x/y: red stone, a gold line above each
   row and one under the last, 2 px dividers at the given x (relative to the
   table) and the edges. The tables of the stats and the character window are
   these. */
static void table(int x, int y, int w, int rows, int h, const int *dividers, int count)
{
    int r, c, total = rows * h + 2;

    fill_stone(Stone::Red, x, y, w, total);
    for (r = 0; r <= rows; r++) {
        gold(Border::Top, x, y + r * h, w, 2);
    }
    for (c = 0; c < count; c++) {
        gold(Border::Left, x + dividers[c], y, 2, total);
    }
    gold(Border::Left, x, y, 2, total);
    gold(Border::Right, x + w - 2, y, 2, total);
}

/* a scroll bar w wide, h high at x/y: an arrow button of button_h at each end and the track between (the
   slider is drawn by its window); the left line is its own; framed = a bar of its own (all four lines),
   else it sits inside a box that has the other three */
void ui_draw_scrollbar(int x, int y, int w, int h, int button_h, bool framed)
{
    int cx = x + 2 + (w - 2 - (framed ? 2 : 0)) / 2, b, r;

    fill_stone(Stone::Red, x, y, w, h);
    gold(Border::Left, x, y, 2, h);
    if (framed) {
        gold(Border::Right, x + w - 2, y, 2, h);
        gold(Border::Top, x, y, w, 2);
        gold(Border::Top, x, y + h - 2, w, 2);
    }
    gold(Border::Top, x, y + button_h - 2, w, 2); /* under the up button */
    gold(Border::Top, x, y + h - button_h, w, 2); /* over the down button */
    for (b = 0; b < 2; b++) {                     /* the arrows: a head of four rows on a shaft, 14 rows in all */
        int top = b ? y + h - button_h + 2 + (button_h - 2 - 14) / 2 : y + (button_h - 2 - 14) / 2;

        for (r = 0; r < 14; r++) {
            int row = b ? 13 - r : r, width = row < 4 ? 2 * (row + 1) : 2;

            fill(cx - width / 2, top + r, width, 1, rgb(186, 165, 62)); /* the title bars' gold, a little lighter */
        }
    }
}

static void stats_table(int x, int y, int rows)
{
    table(x, y, STATS_TOTAL_W, rows, 14, STATS_DIVIDERS, 5);
}

/* attributes, skills, spells (titled tables), Update below the last */
static void stats_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_STATS].x, y = l.panels[UI_STATS].y, skills = skill_rows_shown(), spells = l.skill_rows - skills,
        t;

    title(y - TITLE_H - 2, "ATTRIBUTES");
    stats_table(x, y, 8); /* attributes, hitpoints, endurance, mana */

    t = ui_row_top(8) - 2; /* the skills' first row line */
    title(y + t - TITLE_H - 2, "SKILLS");
    if (skills) {
        stats_table(x, y + t, skills);
    }
    if (spells) {
        t = ui_row_top(8 + skills) - 2;
        title(y + t - TITLE_H - 2, "SPELLS");
        stats_table(x, y + t, spells);
    }
    t = ui_row_top(8 + l.skill_rows) - 2; /* the last table's closing line: Update's top */
    fill_stone(Stone::Red, x + STATS_DIVIDERS[0], y + t, STATS_TOTAL_W - STATS_DIVIDERS[0], 16);
    gold(Border::Top, x + STATS_DIVIDERS[0], y + t, STATS_TOTAL_W - STATS_DIVIDERS[0], 2);
    gold(Border::Top, x + STATS_DIVIDERS[0], y + t + 14, STATS_TOTAL_W - STATS_DIVIDERS[0], 2);
    gold(Border::Left, x + STATS_DIVIDERS[0], y + t, 2, 16); /* left of Update */
    gold(Border::Left, x + STATS_DIVIDERS[4], y + t, 2, 16); /* Update | points */
    gold(Border::Right, x + STATS_TOTAL_W - 2, y + t, 2, 16);

    if (l.skill_rows < l.skill_count) { /* the scroll bar: arrows and the track between */
        t = ui_row_top(8) - 2;
        ui_draw_scrollbar(x + STATS_TOTAL_W - 2, y + t, 15, ui_stats_bar_h(), ui_stats_bar_button(), true);
    }
}

/* the minimap's frame: gold lines around it, black inside */
static void minimap_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_MINIMAP].x - 3, y = l.panels[UI_MINIMAP].y - 3, s = l.panels[UI_MINIMAP].w + 6;

    app().renderer->fillrect(x, y, s, s, 0);
    gold(Border::Top, x, y, s, 2);            /* top */
    gold(Border::Bottom, x, y + s - 2, s, 2); /* bottom */
    gold(Border::Left, x, y, 2, s);           /* left */
    gold(Border::Right, x + s - 2, y, 2, s);  /* right */
}

/* the backpack's slots: a table of 35 px cells, as tall and wide as the frame's were */
static void inventory_frame(void)
{
    Layout &l = client().layout;
    int dividers[MAXINV], c;

    for (c = 1; c < l.inv_cols && c < MAXINV; c++) {
        dividers[c - 1] = c * 35;
    }
    table(l.panels[UI_INV].x - 1, l.panels[UI_INV].y, l.inv_cols * 35 + 2, l.inv_rows, 35, dividers,
          max(0, min(l.inv_cols, MAXINV) - 1));
}

/* a box of the frame's stone with its gold border */
static void stone_box(Stone stone, int x, int y, int w, int h)
{
    fill_stone(stone, x, y, w, h);            /* the stone: 3 x 2 of its 90 x 102 repeat: no seams */
    gold(Border::Top, x, y, w, 2);            /* top */
    gold(Border::Bottom, x, y + h - 2, w, 2); /* bottom */
    gold(Border::Left, x, y, 2, h);           /* left */
    gold(Border::Right, x + w - 2, y, 2, h);  /* right */
}

void ui_draw_box(int x, int y, int w, int h)
{
    stone_box(Stone::Red, x, y, w, h);
}

void ui_draw_navy_box(int x, int y, int w, int h)
{
    stone_box(Stone::Navy, x, y, w, h);
}

/* the purse: a pile of gold and a pile of silver (cut from the coin
   buttons) with the amounts beside them (purse.cpp) */
static void purse_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_PURSE].x, y = l.panels[UI_PURSE].y, w = l.panels[UI_PURSE].w;

    ui_draw_box(x, y, w, l.panels[UI_PURSE].h);
    gold(Border::Left, x + w / 2 - 2, y, 2, l.panels[UI_PURSE].h); /* between them */
}

static void log_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_LOG].x, y = l.panels[UI_LOG].y, w = l.panels[UI_LOG].w, h = l.panels[UI_LOG].h;

    fill_stone(Stone::Red, x, y, w, h);         /* the stone: 3 x 2 of its 90 x 102 repeat: no seams */
    gold(Border::Top, x, y, w, 2);              /* top */
    gold(Border::Bottom, x, y + h - 2, w, 2);   /* bottom */
    gold(Border::Divider, x, y + h - 14, w, 1); /* above the input line */
    gold(Border::Left, x, y, 2, h);             /* left */
    gold(Border::Right, x + w - 2, y, 2, h);    /* right */
}

/* the character panel: its title, the frame's two equipment columns on
   either side, stone between them (portrait, names, bars: engine.cpp), the
   vitals and the values side by side below */
static void character_frame(void)
{
    Layout &l = client().layout;
    static const int VITALS_DIVIDERS[2] = {106, 132}; /* names | now | most */
    static const int INFO_DIVIDERS[1] = {90};         /* names | values */
    static const char *const caption[2][6][2] = {
            {{"Head", 0}, {"Body", 0}, {"Neck", 0}, {"Right", "Hand"}, {"Right", "Ring"}, {"Legs", 0}},
            {{"Back", 0}, {"Arms", 0}, {"Belt", 0}, {"Left", "Hand"}, {"Left", "Ring"}, {"Feet", 0}}};
    static const int worn_nr[12] = {
            WN_HEAD,  WN_CLOAK, WN_BODY,  WN_ARMS,  WN_NECK, WN_BELT,
            WN_RHAND, WN_LHAND, WN_RRING, WN_LRING, WN_LEGS, WN_FEET}; /* slot n: column n % 2, row n / 2 */
    int x = l.panels[UI_WORN].x, y = l.panels[UI_WORN].y, c, r, k;

    for (c = 0; c < 2; c++) { /* the equipment: a column of six slots on each side, named while empty */
        int cx = c ? x + l.panels[UI_WORN].w - 37 : x;

        table(cx, y, 37, 6, 35, nullptr, 0);
        for (r = 0; r < 6; r++) {
            int worn = client().world.show_look ? client().world.look.worn[worn_nr[r * 2 + c]]
                                                : client().world.pl.worn[worn_nr[r * 2 + c]];

            for (k = 0; k < 2 && !worn && caption[c][r][k]; k++) { /* a slot with something in it needs no name */
                int lines = caption[c][r][1] ? 2 : 1;

                label(cx + 2, y + r * 35 + 2, 33, 33, (k * 2 + 1 - lines) * 5, caption[c][r][k]);
            }
        }
    }
    ui_draw_box(l.panels[UI_CHAR].x, y, l.panels[UI_CHAR].w, 212);
    table(l.panels[UI_VITALS].x, l.panels[UI_VITALS].y, 161, 3, 14, VITALS_DIVIDERS,
          2); /* hitpoints, endurance, mana */
    table(l.panels[UI_INFO].x - 1, l.panels[UI_INFO].y - 1, 161, 3, 14, INFO_DIVIDERS,
          1); /* weapon, armor, experience */
}

/* the stone behind the world (and under the windows) */
void ui_draw_background(void)
{
    fill_stone(Stone::Navy, 0, 0, app().renderer->width(), app().renderer->height());
}

/* a window's picture, with its title bar */
void ui_draw_window(int id)
{
    Layout &l = client().layout;
    const UiWindow &w = l.windows[id];

    switch (id) {
    case W_STATS:
        stats_frame(); /* its title and its tables' */
        return;
    case W_MAP:
        minimap_frame();
        break;
    case W_SPELLS:
        ui_draw_box(l.panels[UI_SPELLS].x, l.panels[UI_SPELLS].y, l.panels[UI_SPELLS].w, l.panels[UI_SPELLS].h);
        break;
    case W_CHAR:
        character_frame();
        break;
    case W_BACKPACK:
        /* stone around the grid, so the backpack is as wide as the window; the purse below shares the box's bottom line */
        ui_draw_box(w.x, l.panels[UI_INV].y - 3, w.w, l.inv_rows * SLOT + 8);
        inventory_frame();
        purse_frame();
        break;
    case W_HOTKEYS:
        ui_draw_box(l.panels[UI_HOTKEYS].x, l.panels[UI_HOTKEYS].y, l.panels[UI_HOTKEYS].w, l.panels[UI_HOTKEYS].h);
        break;
    case W_MENU:
        ui_draw_box(l.panels[UI_MENU].x, l.panels[UI_MENU].y, l.panels[UI_MENU].w, l.panels[UI_MENU].h);
        break;
    case W_CHAT:
        log_frame();
        break;
    }
    ui_title(w.x, w.y, w.title_w, ui_window_info[id].title);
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
    const ui_rect &w = client().layout.world;

    return x >= w.x && x < w.x + w.w && y >= w.y && y < w.y + w.h && !ui_over_panel(x, y);
}
