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

extern struct ui_rect ui[UI_PANELS];

/* the panels' sizes in rows and columns */
extern int ui_skill_rows;             /* skills shown at once */
extern int ui_skill_count;            /* skills in the list (classic: all 50, modern: the learned ones) */
extern int ui_inv_cols, ui_inv_rows;  /* backpack slots shown (of 40) */
extern int ui_log_lines, ui_log_cols; /* chat lines shown, characters per line */
extern int ui_map_zoom;               /* minimap: pixels per map point */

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
extern struct ui_char_geo ui_cg;
extern const struct ui_rect ui_walk_square[4]; /* North, East, West, South in UI_AUTOWALK */

#define UI_SKILLS    50  /* skill list entries (skill_order) */
#define UI_INV_SLOTS 40  /* backpack slots (pl.item) */
#define UI_LOG_WIDTH 256 /* longest stored chat line, with the 0 */

/* the modern layout's world area and whether it is on */
extern int ui_modern;
extern int ui_classic;
extern struct ui_rect ui_world;
/* the tiles that take clicks (mouse_mapbox) */
extern int ui_map_x0, ui_map_x1, ui_map_y0, ui_map_y1;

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
extern int ui_stat_wide; /* modern: the tables are this much wider (in the cost column) */
int ui_row_top(int row); /* the row's top inside UI_STATS (classic: 2 + row * 14) */
int ui_row_at(int y);    /* the row at y inside UI_STATS, -1 between the sections */

/* is (x,y) inside panel p? */
int ui_inside(int p, int x, int y);

#endif
