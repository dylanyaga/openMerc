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

#define RIGHT_W 330                    /* the right column */
#define LEFT_W  276                    /* attributes, skills, spells, the minimap below them */
#define STATS_W 207                    /* the frame's stats table, to its gold edge */
#define WIDE    55                     /* the tables as wide as the minimap's frame (262) */
#define MAP_BOX 262                    /* the minimap at 2x (256) in its frame */
#define TITLE_H UI_TITLE_H             /* a section's title bar */
#define SECTION 34                     /* a table's closing line, a gap, a title bar (before skills, spells) */
#define CHAR_W  (RIGHT_W - 8 - 2 * 37) /* the character between the two equipment columns */
#define SPELL_W UI_SPELL_W
#define SPELL_H UI_SPELL_H
#define SLOT    35 /* a backpack slot */

const UiWindowInfo ui_window_info[UI_WINDOWS] = {{"stats", "ATTRIBUTES", Resize::Rows},
                                                 {"map", "MAP", Resize::Steps},
                                                 {"spells", "ACTIVE SPELLS", Resize::None},
                                                 {"character", "CHARACTER", Resize::None},
                                                 {"backpack", "BACKPACK", Resize::Grid},
                                                 {"hotkeys", "HOTKEYS", Resize::None},
                                                 {"chat", "CHAT", Resize::Free}};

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
    case UI_BUTTONS:
        return W_HOTKEYS;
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
        l.panels[UI_STATS].x = x + 1;
        l.panels[UI_STATS].y = body + 2;
        l.panels[UI_STATS].w = STATS_W + WIDE + (l.skill_rows < l.skill_count ? 12 : 0); /* with the scroll bar */
        l.panels[UI_STATS].h = ui_row_top(8 + l.skill_rows) + 14;                        /* down to Update */
        w.title_w = STATS_W + WIDE + 2;
        w.w = l.panels[UI_STATS].w + 2;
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
        l.panels[UI_SPELLS] = (struct ui_rect){x + 2, body + 2, RIGHT_W - 8, l.right_spell_rows * SPELL_H + 4};
        w.title_w = w.w = RIGHT_W - 4;
        w.h = TITLE_H + 2 + l.panels[UI_SPELLS].h;
        break;
    case W_CHAR:
        l.panels[UI_WORN] = (struct ui_rect){x + 2, body + 2, RIGHT_W - 8, 212};
        l.panels[UI_CHAR] = (struct ui_rect){x + 2 + 37, body + 2, CHAR_W, 212};
        l.panels[UI_VITALS] = (struct ui_rect){x + 2, body + 2 + 214, 158, 42};
        l.panels[UI_INFO] = (struct ui_rect){x + 166, body + 2 + 215, 158, 45};
        w.title_w = w.w = RIGHT_W - 4;
        w.h = TITLE_H + 2 + 215 + 45 + 2;
        break;
    case W_BACKPACK: {
        int box_w;

        fit_backpack(l);
        w.title_w = w.w = max(l.inv_cols * SLOT + 46, 210);
        box_w = w.w - 4;
        l.panels[UI_INV] = (struct ui_rect){x + 2 + (box_w - (l.inv_cols * SLOT + 3)) / 2 + 2, body + 4,
                                            l.inv_cols * SLOT + 3, l.inv_rows * SLOT + 2};
        l.panels[UI_PURSE] = (struct ui_rect){x + 2, body + 8 + l.inv_rows * SLOT, box_w, 32};
        w.h = TITLE_H + l.inv_rows * SLOT + 8 + 32;
        break;
    }
    case W_HOTKEYS:
        l.panels[UI_BUTTONS] = (struct ui_rect){x - 2, body - 1, 196, 100};
        w.title_w = w.w = 194;
        w.h = TITLE_H + 2 + 96;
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
    if (w.minimized) { /* only the title bar is left: no panel of the window takes a click */
        w.h = TITLE_H;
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
    default: /* W_HOTKEYS */
        *x = x0 + 134, *y = h - 124;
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
        if (w.w && x >= w.x && y >= w.y && x < w.x + w.w && y < w.y + w.h) {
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

struct ui_rect ui_minimize_rect(int id)
{
    const UiWindow &w = client().layout.windows[id];

    return {w.x + w.title_w - 33, w.y + 5, 12, 13};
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
        l.skill_cap = max(3, min(UI_SKILLS, (want_h - TITLE_H - 4 - (2 + 8 * 14 + 2 * SECTION + 14)) / 14));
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

    /* the portrait, the bars and the equipment inside the character's window */
    l.cg = (struct ui_char_geo){{2, RIGHT_W - 8 - 37 + 2}, 2,   60, 16, 2,  0, CHAR_W, 4, 146, 157, CHAR_W - 34, 2,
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

/* ---- the panels' pictures, cut from the classic frame (sprite 1) ---- */

#define FRAME 1

/* a piece of the frame, once */
static void piece(int sx, int sy, int sw, int sh, int dx, int dy)
{
    app().renderer->sprite_rect(FRAME, sx, sy, sw, sh, dx, dy, sw, sh);
}

/* frame rows sx..sx+sw, sy..sy+h at dx/dy, widened by WIDE inside the cost
   column (x 170 of the frame), so the numbers keep their places. The added
   part is one piece of row msy of the frame (x 40.., inside the name column,
   which has no dividers): one stretch of line and stone, not a repeated
   slice (that made the gold line jagged) */
static void wide_rows(int sx, int sy, int sw, int h, int msy, int dx, int dy, int rows)
{
    int r;

    for (r = 0; r < rows; r++, dy += h) {
        piece(sx, sy, 170 - sx, h, dx, dy);
        piece(40, msy, WIDE, h, dx + 170 - sx, dy);
        piece(170, sy, sx + sw - 170, h, dx + 170 - sx + WIDE, dy);
    }
}

/* table rows at dx/dy, each a different row of the frame's stats table (its
   18 rows of 14, y 0-251, have the same columns), starting at frame row
   first: one row repeated showed its pattern over and over */
static void varied_rows(int first, int dx, int dy, int rows)
{
    int r, sy;

    for (r = 0; r < rows; r++) {
        sy = 14 * ((first + r) % 18);
        wide_rows(0, sy, STATS_W, 14, sy, dx, dy + r * 14, 1);
    }
}

void ui_title(int x, int y, int w, const char *text)
{
    ui_draw_box(x, y, w, TITLE_H);
    app().renderer->xputtext(x + 8, y + 7, 1, (char *)"%s", text);
}

/* a title bar over the stats' tables, at the window's left edge */
static void title(int y, const char *text)
{
    ui_title(client().layout.windows[W_STATS].x, y, STATS_W + WIDE + 2, text);
}

/* attributes, skills, spells (titled tables), Update below the last */
static void stats_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_STATS].x, y = l.panels[UI_STATS].y, skills = skill_rows_shown(), spells = l.skill_rows - skills,
        t;

    title(y - TITLE_H - 2, "ATTRIBUTES");
    wide_rows(0, 0, STATS_W, 112, 0, x, y, 1); /* attributes, hitpoints, endurance, mana */
    wide_rows(0, 14, STATS_W, 2, 14, x, y + 112, 1);

    t = ui_row_top(8) - 2; /* the skills' first row line */
    title(y + t - TITLE_H - 2, "SKILLS");
    varied_rows(8, x, y + t, skills);
    if (spells) {
        wide_rows(0, 14, STATS_W, 2, 14, x, y + t + skills * 14, 1);
        t = ui_row_top(8 + skills) - 2;
        title(y + t - TITLE_H - 2, "SPELLS");
        varied_rows(3, x, y + t, spells);
    }
    t = ui_row_top(8 + l.skill_rows) - 2;
    wide_rows(0, 252, STATS_W, 2, 182, x, y + t, 1);                    /* the line above Update, whole width */
    wide_rows(108, 254, STATS_W - 108, 12, 184, x + 108, y + t + 2, 1); /* Update's cells; left of them nothing */
    wide_rows(108, 266, 99, 2, 14, x + 108, y + t + 14, 1);             /* the line under its cells */

    if (l.skill_rows < l.skill_count) { /* the scroll bar: arrows and the track between */
        t = ui_row_top(8) - 2;
        app().renderer->sprite_rect(FRAME, 205, 182, 15, 14, x + 205 + WIDE, y + t, 15, l.skill_rows * 14);
        piece(205, 112, 15, 42, x + 205 + WIDE, y + t);
        piece(205, 210, 15, 42, x + 205 + WIDE, y + t + l.skill_rows * 14 - 42);
    }
}

/* the minimap's frame: gold lines around it, black inside */
static void minimap_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_MINIMAP].x - 3, y = l.panels[UI_MINIMAP].y - 3, s = l.panels[UI_MINIMAP].w + 6;

    app().renderer->fillrect(x, y, s, s, 0);
    app().renderer->border_rect(Border::Top, x, y, s, 2);            /* top */
    app().renderer->border_rect(Border::Bottom, x, y + s - 2, s, 2); /* bottom */
    app().renderer->border_rect(Border::Left, x, y, 2, s);           /* left */
    app().renderer->border_rect(Border::Right, x + s - 2, y, 2, s);  /* right */
}

static void inventory_frame(void)
{
    Layout &l = client().layout;
    int gx = l.panels[UI_INV].x - 1, gy = l.panels[UI_INV].y, c, r;

    for (r = 0; r < l.inv_rows; r++) {
        app().renderer->sprite_rect(FRAME, 218, 0, 35, 35, gx, gy + r * 35, l.inv_cols * 35, 35); /* the slots */
        piece(288, 0, 2, 35, gx + l.inv_cols * 35, gy + r * 35);                                  /* right edge */
    }
    for (c = 0; c < l.inv_cols; c++) {
        piece(218, 175, 35, 2, gx + c * 35, gy + l.inv_rows * 35); /* bottom edge */
    }
    piece(288, 175, 2, 2, gx + l.inv_cols * 35, gy + l.inv_rows * 35);
}

/* a box of the frame's stone with its gold border */
static void stone_box(Stone stone, int x, int y, int w, int h)
{
    app().renderer->stone_rect(stone, x, y, w, h);        /* the stone: 3 x 2 of its 90 x 102 repeat: no seams */
    app().renderer->border_rect(Border::Top, x, y, w, 2); /* top */
    app().renderer->border_rect(Border::Bottom, x, y + h - 2, w, 2); /* bottom */
    app().renderer->border_rect(Border::Left, x, y, 2, h);           /* left */
    app().renderer->border_rect(Border::Right, x + w - 2, y, 2, h);  /* right */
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
    piece(274, 203, 29, 30, x, y + 1);                                                    /* the 1,000 gold pile */
    piece(246, 175, 30, 30, x + w / 2, y + 1);                                            /* the 10 silver pile */
    app().renderer->border_rect(Border::Left, x + w / 2 - 2, y, 2, l.panels[UI_PURSE].h); /* between them */
}

static void log_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_LOG].x, y = l.panels[UI_LOG].y, w = l.panels[UI_LOG].w, h = l.panels[UI_LOG].h;

    app().renderer->stone_rect(Stone::Red, x, y, w, h);   /* the stone: 3 x 2 of its 90 x 102 repeat: no seams */
    app().renderer->border_rect(Border::Top, x, y, w, 2); /* top */
    app().renderer->border_rect(Border::Bottom, x, y + h - 2, w, 2);   /* bottom */
    app().renderer->border_rect(Border::Divider, x, y + h - 14, w, 1); /* above the input line */
    app().renderer->border_rect(Border::Left, x, y, 2, h);             /* left */
    app().renderer->border_rect(Border::Right, x + w - 2, y, 2, h);    /* right */
}

/* the character panel: its title, the frame's two equipment columns on
   either side, stone between them (portrait, names, bars: engine.cpp), the
   vitals and the values side by side below */
static void character_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_WORN].x, y = l.panels[UI_WORN].y;

    piece(301, 0, 37, 212, x, y);                            /* Head, Body, Neck, Right Hand, Right Ring, Legs */
    piece(336, 0, 37, 212, x + l.panels[UI_WORN].w - 37, y); /* Back, Arms, Belt, Left Hand, Left Ring, Feet */
    ui_draw_box(l.panels[UI_CHAR].x, y, l.panels[UI_CHAR].w, 212);
    /* vitals: hitpoints, endurance, mana; their table is 2 narrower than the
       values' in the frame: a slice of a row widens it, then its edge */
    piece(0, 266, 155, 42, l.panels[UI_VITALS].x, l.panels[UI_VITALS].y);
    piece(150, 266, 2, 42, l.panels[UI_VITALS].x + 155, l.panels[UI_VITALS].y);
    piece(155, 266, 2, 42, l.panels[UI_VITALS].x + 157, l.panels[UI_VITALS].y);
    /* the line under Mana (the frame's own there is faint: a row line) */
    piece(0, 294, 155, 2, l.panels[UI_VITALS].x, l.panels[UI_VITALS].y + 42);
    piece(150, 294, 2, 2, l.panels[UI_VITALS].x + 155, l.panels[UI_VITALS].y + 42);
    piece(155, 294, 2, 2, l.panels[UI_VITALS].x + 157, l.panels[UI_VITALS].y + 42);
    piece(641, 239, 159, 44, l.panels[UI_INFO].x - 1, l.panels[UI_INFO].y - 1); /* weapon, armor, experience */
}

/* the stone behind the world (and under the windows) */
void ui_draw_background(void)
{
    app().renderer->stone_rect(Stone::Navy, 0, 0, app().renderer->width(), app().renderer->height());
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
        /* stone around the grid, so the backpack is as wide as the window */
        ui_draw_box(w.x + 2, l.panels[UI_INV].y - 2, w.w - 4, l.inv_rows * SLOT + 6);
        inventory_frame();
        purse_frame();
        break;
    case W_HOTKEYS:
        piece(606, 503, 194, 96, l.panels[UI_BUTTONS].x + 2, l.panels[UI_BUTTONS].y + 3); /* buttons */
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
