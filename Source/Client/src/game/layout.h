/*
 * The interface's panels: where each part of the game screen is drawn and
 * where it takes clicks. Every position in engine.c (drawing) and input.c
 * (mouse) is relative to its panel's corner, so a layout only sets these.
 *
 * layout_classic() is the original 800x600 interface: the panels sit where
 * the frame picture (sprite 1) has them.
 */
#ifndef OPENMERC_LAYOUT_H
#define OPENMERC_LAYOUT_H

enum ui_panel {
    UI_STATS,   /* attributes, hitpoints/endurance/mana, skills (+ scroll), Update */
    UI_INV,     /* the backpack slots and their scroll bar */
    UI_MONEY,   /* the coin buttons below the backpack */
    UI_WORN,    /* equipment (or the equipment of the character looked at) */
    UI_CHAR,    /* portrait, name, rank, bars, spells, money */
    UI_LOG,     /* the chat/log lines and the input line */
    UI_INFO,    /* weapon value, armor value, experience */
    UI_BUTTONS, /* speed/option buttons and the twelve user buttons */
    UI_MINIMAP, /* the 128x128 map */
    UI_SHOP,    /* a shop or depot, when open */
    UI_PANELS
};

struct ui_rect {
    int x, y, w, h;
};

extern struct ui_rect ui[UI_PANELS];

/* the panels' sizes in rows and columns */
extern int ui_skill_rows;             /* skills shown at once (of 50) */
extern int ui_inv_cols, ui_inv_rows;  /* backpack slots shown (of 40) */
extern int ui_log_lines, ui_log_cols; /* chat lines shown, characters per line */

#define UI_SKILLS    50  /* skilltab entries */
#define UI_INV_SLOTS 40  /* backpack slots (pl.item) */
#define UI_LOG_WIDTH 256 /* longest stored chat line, with the 0 */

void layout_classic(void);

/* is (x,y) inside panel p? */
int ui_inside(int p, int x, int y);

#endif
