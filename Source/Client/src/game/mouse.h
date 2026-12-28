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
 * What a click, a right click or a move of the mouse means for each panel:
 * the logic behind the Panel objects' `mouse` (no drawing). Each returns 1
 * when the position was the panel's. mouse() (input.cpp) offers the position
 * to the panels in turn, then to the world.
 */
#ifndef OPENMERC_MOUSE_H
#define OPENMERC_MOUSE_H

#include <span>
#include <vector>

/* the keys that change what a click means, as they are held now */
enum HeldKeys {
    HELD_SHIFT = 1,
    HELD_CTRL = 2,
    HELD_ALT = 4
};
int held_keys(void); /* (input.cpp) */

void button_help(int nr);                    /* a right click on button nr: what it says or assigns (buttons.cpp) */
int mouse_inventory(int x, int y, int mode); /* the backpack, the worn items, the character (inventory.cpp) */
int mouse_worn(int x, int y, int mode);      /* the worn items (inventory.cpp) */
int mouse_shop(int x, int y, int mode);      /* the shop window (shop.cpp) */
/* a button of the Menu: its number, the cell (column, row; ui_menu_cell), its label, whether it is lit (null: never),
   and whether it is there also when the game is over */
struct MenuButton {
    int nr;
    int col, row;
    const char *label;
    bool (*lit)(int nr);
    bool stays;
};
#define UI_MENU_WINDOW_NR 28 /* the Menu's window buttons are 28..35: 28 + the window's number */
/* what stands before a row of them */
struct MenuHeading {
    int row;
    const char *text;
};
std::span<const MenuHeading> menu_headings(void); /* (none when the game is over) */
int menu_button_count(void);
const MenuButton &menu_button(int i);               /* the i-th button drawn in the Menu */
int mouse_hotkeys(int x, int y, int state);         /* the twelve user buttons (buttons.cpp) */
int mouse_backpack_arrows(int x, int y, int state); /* the backpack's scroll arrows (buttons.cpp) */
int mouse_skill_arrows(int x, int y, int state);    /* the skill list's scroll arrows (buttons.cpp) */
void scroll_backpack(int rows);                     /* the backpack by so many rows (down > 0), within its slots */
void scroll_skills(int rows);                       /* the skill list by so many rows (down > 0), within the list */
int mouse_menu(int x, int y, int state);    /* the Menu: window buttons, speed and option buttons (buttons.cpp) */
int mouse_stats(int x, int y, int state);   /* the attributes and skills (stats.cpp) */
void mouse_mapbox(int x, int y, int state); /* the world (world_mouse.cpp) */
int world_item_under(int x, int y);         /* the map index of the item at a canvas point, -1 for none */

#endif
