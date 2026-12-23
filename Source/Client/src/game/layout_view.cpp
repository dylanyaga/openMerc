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
 * The windows' pictures, drawn from the stone and the gold lines: boxes,
 * tables, title bars, scroll bars and what lies behind the panels. Where they
 * stand is layout.cpp's.
 */
#include "core/compat.h"
#include <stdio.h>
#include <string.h>
#include "app/app.h"
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/equipment.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "app/client_root.h"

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
    ui_draw_box(x, y, w, UI_TITLE_H);
    ui_text(x + 8, y + 7, 1, TextStyle(), text);
}

/* a title bar over the stats' tables, at the window's left edge */
static void title(int y, const char *text)
{
    char head[48];

    snprintf(head, sizeof head, "%-17sBase Mod", text); /* the headings sit over the two number columns */
    ui_title(client().layout.windows[W_STATS].x, y, UI_STATS_TABLE_W, head);
}

/* the stats tables' columns (panel x of each 2 px divider): names | base |
   modified | + | - | cost */
static const int STATS_DIVIDERS[5] = {106, 132, 168, 181, 194};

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
    table(x, y, UI_STATS_TABLE_W, rows, 14, STATS_DIVIDERS, 5);
}

/* attributes, skills, spells (titled tables), Update below the last */
static void stats_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_STATS].x, y = l.panels[UI_STATS].y, skills = ui_skill_rows_shown(),
        spells = l.skill_rows - skills, t;

    title(y - UI_TITLE_H - 2, "ATTRIBUTES");
    stats_table(x, y, 8); /* attributes, hitpoints, endurance, mana */

    t = ui_row_top(8) - 2; /* the skills' first row line */
    title(y + t - UI_TITLE_H - 2, "SKILLS");
    if (skills) {
        stats_table(x, y + t, skills);
    }
    if (spells) {
        t = ui_row_top(8 + skills) - 2;
        title(y + t - UI_TITLE_H - 2, "SPELLS");
        stats_table(x, y + t, spells);
    }
    t = ui_row_top(8 + l.skill_rows) - 2; /* the last table's closing line: Update's top */
    fill_stone(Stone::Red, x + STATS_DIVIDERS[0], y + t, UI_STATS_TABLE_W - STATS_DIVIDERS[0], 16);
    gold(Border::Top, x + STATS_DIVIDERS[0], y + t, UI_STATS_TABLE_W - STATS_DIVIDERS[0], 2);
    gold(Border::Top, x + STATS_DIVIDERS[0], y + t + 14, UI_STATS_TABLE_W - STATS_DIVIDERS[0], 2);
    gold(Border::Left, x + STATS_DIVIDERS[0], y + t, 2, 16); /* left of Update */
    gold(Border::Left, x + STATS_DIVIDERS[4], y + t, 2, 16); /* Update | points */
    gold(Border::Right, x + UI_STATS_TABLE_W - 2, y + t, 2, 16);

    if (l.skill_rows < l.skill_count) { /* the scroll bar: arrows and the track between */
        t = ui_row_top(8) - 2;
        ui_draw_scrollbar(x + UI_STATS_TABLE_W - 2, y + t, 15, ui_stats_bar_h(), ui_stats_bar_button(), true);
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
   either side, stone between them (portrait, names, bars: character_view.cpp), the
   vitals and the values side by side below */
static void character_frame(void)
{
    Layout &l = client().layout;
    static const int VITALS_DIVIDERS[2] = {106, 132}; /* names | now | most */
    static const int INFO_DIVIDERS[1] = {90};         /* names | values */
    const int x = l.panels[UI_WORN].x, y = l.panels[UI_WORN].y;
    const unsigned short *looked_at = client().world.show_look ? client().world.look.worn : nullptr;

    table(x, y, 37, 6, 35, nullptr, 0); /* the equipment: a column of six on each side */
    table(x + l.panels[UI_WORN].w - 37, y, 37, 6, 35, nullptr, 0);
    for (int n = 0; n < EQUIP_PLACES; n++) { /* named while empty */
        const EquipPlace &place = equip_places[n];
        const int lines = place.name[1] ? 2 : 1;

        if (looked_at ? looked_at[place.worn] != 0 : client().world.pl.worn[place.worn] != 0) {
            continue;
        }
        for (int k = 0; k < lines; k++) {
            label(n % 2 ? x + l.panels[UI_WORN].w - 35 : x + 2, y + n / 2 * 35 + 2, 33, 33, (k * 2 + 1 - lines) * 5,
                  place.name[k]);
        }
    }
    ui_draw_box(l.panels[UI_CHAR].x, y, l.panels[UI_CHAR].w, 212);
    table(l.panels[UI_VITALS].x, l.panels[UI_VITALS].y, 161, 3, 14, VITALS_DIVIDERS,
          2); /* hitpoints, endurance, mana */
    table(l.panels[UI_INFO].x - 1, l.panels[UI_INFO].y - 1, 161, 3, 14, INFO_DIVIDERS,
          1); /* weapon, armor, experience */
}

static void spells_frame(void)
{
    const ui_rect &p = client().layout.panels[UI_SPELLS];

    ui_draw_box(p.x, p.y, p.w, p.h);
}

/* stone round the grid, so the backpack is as wide as its window; the purse below shares the box's bottom line */
static void backpack_frame(void)
{
    const Layout &l = client().layout;

    ui_draw_box(l.windows[W_BACKPACK].x, l.panels[UI_INV].y - 3, l.windows[W_BACKPACK].w, l.inv_rows * UI_SLOT + 8);
    inventory_frame();
    if (const ui_rect bar = ui_backpack_bar(); bar.w) {
        ui_draw_scrollbar(bar.x, bar.y, bar.w, bar.h, UI_BACKPACK_BUTTON, true);
    }
    purse_frame();
}

static void hotkeys_frame(void)
{
    const ui_rect &p = client().layout.panels[UI_HOTKEYS];

    ui_draw_box(p.x, p.y, p.w, p.h);
}

static void quests_frame(void)
{
    const ui_rect &p = client().layout.panels[UI_QUESTS];

    ui_draw_box(p.x, p.y, p.w, p.h);
}

static void menu_frame(void)
{
    const ui_rect &p = client().layout.panels[UI_MENU];

    ui_draw_box(p.x, p.y, p.w, p.h);
}

/* the stone behind the world (and under the windows) */
void ui_draw_background(void)
{
    fill_stone(Stone::Navy, 0, 0, app().renderer->width(), app().renderer->height());
}

void ui_draw_window(int id)
{
    /* by window (enum ui_window); the stats draw the titles of their three tables themselves */
    static void (*const frames[UI_WINDOWS])(void) = {stats_frame,     minimap_frame,  spells_frame,
                                                     character_frame, backpack_frame, hotkeys_frame,
                                                     log_frame,       quests_frame,   menu_frame};
    const UiWindow &w = client().layout.windows[id];

    frames[id]();
    if (id != W_STATS) {
        ui_title(w.x, w.y, w.title_w, ui_window_title(id));
    }
}
