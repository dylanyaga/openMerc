/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Sprites in a picker: every one in the same square cell, scaled to fit it and centred, with one zoom for all the
   pickers (the cell's side). */
#ifndef STUDIO_SPRITE_CELL_H
#define STUDIO_SPRITE_CELL_H

#include "gfx/sprite_store.h"

/* the cell's side in pixels, shared by every sprite picker */
float &sprite_cell_size();
/* a slider for it */
void sprite_zoom_slider();
/* one cell holding sprite s (nullptr: a "?"), highlighted when current; true when clicked. Put it in a PushID. */
bool sprite_cell(const Sprite *s, bool current);
/* how many cells fit in a row of the space left */
int sprite_cell_columns();

#endif
