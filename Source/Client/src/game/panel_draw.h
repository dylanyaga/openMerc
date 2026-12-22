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
 * What the drawing files share: a position inside a panel's rectangle, and
 * the interface's boxes, titles and scroll bars.
 */
#ifndef OPENMERC_PANEL_DRAW_H
#define OPENMERC_PANEL_DRAW_H

#include "gfx/render.h"
#include "game/panel.h"

#define PX(p, dx) (client().layout.panels[p].x + (dx))
#define PY(p, dy) (client().layout.panels[p].y + (dy))

#define MAXTS 20 /* the load percentage sits this far below the info panel's top */

/* the interface's own pictures (layout_view.cpp) */
void ui_text(int x, int y, int font, const TextStyle &style, const char *text); /* a line of the interface's text */
void ui_title(int x, int y, int w, const char *text);                           /* a title bar */
void ui_draw_box(int x, int y, int w, int h);                                   /* stone with a gold border */
void ui_draw_navy_box(int x, int y, int w, int h);                              /* the same on the navy stone */
/* a scroll bar's two arrows and its track; framed: with all four lines */
void ui_draw_scrollbar(int x, int y, int w, int h, int button_h, bool framed);
void ui_draw_background(void); /* the stone behind the world */
void ui_draw_window(int id);   /* a window's picture, titled */

extern const Panel stats_panel, inventory_panel, hotkeys_panel, menu_panel, info_panel, load_panel, vitals_panel,
        log_panel, shop_panel, character_panel, minimap_panel;

#endif
