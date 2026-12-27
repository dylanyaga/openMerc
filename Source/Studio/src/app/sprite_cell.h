/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Sprites in a picker: every cell has the same size, 64 x 96 pixels at zoom 1 (the size of all but a handful of the
   world's sprites), and sprites stand on the cell's bottom middle at the same scale, so a floor looks as small next
   to a lamp post as it is in the game. A bigger sprite shrinks to fit. One zoom for all the pickers. */
#ifndef STUDIO_SPRITE_CELL_H
#define STUDIO_SPRITE_CELL_H

#include <functional>

#include "gfx/sprite_store.h"

/* the zoom (0.5 to 2.5) shared by every sprite picker */
float &sprite_zoom();
/* a slider for it */
void sprite_zoom_slider();
/* the cell's width and height at the current zoom */
float sprite_cell_width();
float sprite_cell_height();
/* one cell holding sprite s (nullptr: a "?"), highlighted when current; true when clicked. Put it in a PushID. */
bool sprite_cell(const Sprite *s, bool current);
/* the tooltip of a hovered cell: the name, what uses it, the size and the sprite at its true size (call when the item is
   hovered) */
void sprite_cell_tooltip(SpriteStore &store, int nr);
/* how many cells fit in a row of the space left */
int sprite_cell_columns();
/* `count` cells in rows of `columns`, inside a child that scrolls: `cell(i)` draws the i-th, and is asked only for those
   in sight. `below` = the height of what stands under each picture. */
void sprite_cell_grid(int count, int columns, float below, const std::function<void(int)> &cell);

#endif
