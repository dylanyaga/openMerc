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

void button_help(int nr);                     /* a right click on button nr: what it says or assigns (buttons.cpp) */
int mouse_inventory(int x, int y, int mode);  /* the backpack, the worn items, the character (inventory.cpp) */
int mouse_worn(int x, int y, int mode);       /* the worn items (inventory.cpp) */
int mouse_shop(int x, int y, int mode);       /* the shop window (shop.cpp) */
int mouse_buttonbox(int x, int y, int state); /* the button box (buttons.cpp) */
int mouse_stats(int x, int y, int state);     /* the attributes and skills (stats.cpp) */
void mouse_mapbox(int x, int y, int state);   /* the world (world_mouse.cpp) */
int world_item_under(int x, int y);           /* the map index of the item at a canvas point, -1 for none */

#endif
