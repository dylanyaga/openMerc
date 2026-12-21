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
 * What the panels' drawing files share: a position inside a panel's
 * rectangle, and the engine's name and rank helpers.
 */
#ifndef OPENMERC_PANEL_DRAW_H
#define OPENMERC_PANEL_DRAW_H

#include "game/panel.h"

#define PX(p, dx) (client().layout.panels[p].x + (dx))
#define PY(p, dy) (client().layout.panels[p].y + (dy))

#define MAXTS 20 /* the load percentage sits this far below the info panel's top */

const char *lookup(int nr, unsigned short id); /* the name of character nr (engine.cpp) */
int points2rank(int v);
extern const char *const rank[24]; /* rank names */

extern const Panel stats_panel, inventory_panel, hotkeys_panel, menu_panel, info_panel, load_panel, vitals_panel,
        log_panel, shop_panel, character_panel, minimap_panel;

#endif
