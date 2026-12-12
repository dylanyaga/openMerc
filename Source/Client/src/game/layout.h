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
 * The interface's panels: where each part of the game screen is drawn and
 * where it takes clicks. Every position in engine.cpp (drawing) and input.cpp
 * (mouse) is relative to its panel's corner, so a layout only sets these.
 *
 * layout_classic() is the original 800x600 interface: the panels sit where
 * the frame picture (sprite 1) has them.
 */
#ifndef OPENMERC_LAYOUT_H
#define OPENMERC_LAYOUT_H

enum ui_panel {
    UI_STATS,     /* attributes, hitpoints/endurance/mana, skills (+ scroll), Update */
    UI_VITALS,    /* current hitpoints, endurance, mana (classic: below Update) */
    UI_INV,       /* the backpack slots and their scroll bar */
    UI_MONEY,     /* the coin buttons below the backpack */
    UI_WORN,      /* equipment (or the equipment of the character looked at) */
    UI_CHAR,      /* portrait, name, rank, bars, spells, money */
    UI_LOG,       /* the chat/log lines and the input line */
    UI_INFO,      /* weapon value, armor value, experience */
    UI_BUTTONS,   /* speed/option buttons and the twelve user buttons */
    UI_MINIMAP,   /* the 128x128 map */
    UI_SHOP,      /* a shop or depot, when open */
    UI_PURSE,     /* modern: gold and silver (classic: none, the coin buttons instead) */
    UI_DIALOG,    /* a window over the world (the purse's) */
    UI_SPELLS,    /* modern: the active spells with their time left (classic: in UI_CHAR) */
    UI_AUTOWALK,  /* modern: the compass that starts walking in a direction */
    UI_LOGSCROLL, /* modern: the chat's scroll bar, at its right edge */
    UI_PANELS
};

struct ui_rect {
    int x, y, w, h;
};

/* where the equipment and the character are drawn inside UI_WORN and
   UI_CHAR (classic: the frame's positions) */
struct ui_char_geo {
    int worn_x[2], worn_y0;                    /* slot n: column n % 2, row n / 2 (35 apart) */
    int sprite_x, sprite_y, sprite_scale;      /* the portrait */
    int text_x, text_w;                        /* names and rank are centred in this */
    int top_name_y, name_y, rank_y;            /* selected/own name; own name; rank */
    int rank_x, rank_spr_y;                    /* the rank insignia */
    int bar_x, bar_y, bar_dy, bar_h, bar_full; /* hitpoints, endurance, mana; full = 100% */
};
/* The isometric minimap: the tile (dx, dy) from the player's, east (x + 1) and
   north (y + 1) as the world view turns them, under the pixel X/Y from the
   box's middle, a tile being 2 * zoom pixels wide and zoom high. */
void ui_iso_tile(int X, int Y, int zoom, int *dx, int *dy);

extern const struct ui_rect ui_walk_square[4]; /* North, East, West, South in UI_AUTOWALK */

#define UI_SKILLS    50  /* skill list entries (skill_order) */
#define UI_INV_SLOTS 40  /* backpack slots (pl.item) */
#define UI_LOG_WIDTH 512 /* longest stored chat entry, with the 0 */

/* the layout in use: client().layout (app/client_root.h); layout_classic()
   and layout_modern() set it */
struct Layout {
    struct ui_rect panels[UI_PANELS] = {};

    /* where the world is drawn: view_x/view_y place the isometric map (the old
       XPOS/YPOS), view_top is the first line of the world (the frame covers the
       lines above it); the renderer reads them */
    int view_x = 0, view_y = 440, view_top = 200; /* the classic interface's */

    /* the panels' sizes in rows and columns */
    int skill_rows = 0;              /* skills shown at once */
    int skill_count = 0;             /* skills in the list (classic: all 50, modern: the learned ones) */
    int inv_cols = 0, inv_rows = 0;  /* backpack slots shown (of 40) */
    int log_lines = 0, log_cols = 0; /* chat lines shown, characters per line */
    int map_zoom = 0;                /* classic minimap: pixels per map point */
    int map_iso_zoom = 2;            /* modern minimap (isometric): the tile's height in pixels; the wheel changes it */

    struct ui_char_geo cg = {};
    int stat_wide = 0; /* modern: the tables are this much wider (in the cost column) */

    /* the modern layout's world area and whether it is on */
    int modern = 0;
    struct ui_rect world = {};
    /* the tiles that take clicks (mouse_mapbox) */
    int map_x0 = 0, map_x1 = 0, map_y0 = 0, map_y1 = 0;

    /* the modern layout's own counts (layout.cpp) */
    int skills_learned = 0; /* learned skills that aren't spells (they sort first) */
    int skill_cap = 0;      /* the skill rows that fit */
    int right_x0 = 0, right_spell_cap = 0, right_spell_rows = 0; /* the right column */
};

/* the smallest canvas the modern layout is made for */
#define UI_MIN_W 1024
#define UI_MIN_H 768

void layout_classic(void);
void layout_modern(int w, int h);
void ui_canvas_for_window(int ww, int wh, int *cw, int *ch);
int ui_over_panel(int x, int y);
void ui_draw_frame(void);                     /* the frame or the panels' pictures */
void ui_draw_box(int x, int y, int w, int h); /* stone with a gold border, from the frame */
void ui_fit_skills(int learned, int spells);
void ui_fit_spells(int active);                   /* modern: the spell panel as tall as the active spells need */
int ui_worn_slot(int x, int y, int *tx, int *ty); /* the equipment slot at x/y (column, row), 0 = none */
void ui_title(int x, int y, int w, const char *text);
/* a section's title bar */ /* modern: the skill list grows with the learned skills */

/* the stats panel's rows: 0-4 attributes, 5-7 hitpoints/endurance/mana,
   8.. the skill rows shown, then Update. The modern layout puts titled
   gaps before the skills and the spells. */
int ui_row_top(int row); /* the row's top inside UI_STATS (classic: 2 + row * 14) */
int ui_row_at(int y);    /* the row at y inside UI_STATS, -1 between the sections */

/* is (x,y) inside panel p? */
int ui_inside(int p, int x, int y);

#endif
