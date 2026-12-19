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
 * layout.toml: where the player put the windows (game/layout.h), kept beside merc.toml. One row per window, from
 * the back of the stack to the front: its name, whether the player moved it, the canvas corner it keeps its
 * distance to (1 = right, 2 = bottom) and the distances, whether the player sized it, its two size units (the
 * skill rows; the minimap's pixels; the backpack's columns and rows; the chat's width and lines), whether it is
 * locked. A missing or damaged file means the default places.
 */
#ifndef OPENMERC_WINDOW_STORE_H
#define OPENMERC_WINDOW_STORE_H

/* reads layout.toml into client().layout; the next layout_modern() puts the windows there */
void load_windows(void);
/* writes it: a new copy beside it, put in place only when every byte was written */
void save_windows(void);

#endif
