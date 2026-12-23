/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Terrain Builder's forms for what hangs on walls and lies on tables: where a decoration is drawn, whether things
   can be put on a foreground picture and how high. */
#ifndef STUDIO_SCENERY_PANEL_H
#define STUDIO_SCENERY_PANEL_H

#include <set>
#include "edit/editor.h"
#include "gfx/sprite_store.h"

/* the shift of a decoration's picture `s` (may be null) in two boxes, and buttons for the places it is mostly put at;
   true when it changed */
bool shift_boxes(const Sprite *s, int &right, int &down);
/* the shift that puts the middle of the picture on a wall's left or right face, or its lower edge on a table */
enum class HangOn {
    LeftFace,
    RightFace,
    Table
};
void hang(const Sprite *s, HangOn where, int &right, int &down);

/* the decorations of the selected tiles */
void decor_form(Editor &ed, const MapData &map, SpriteStore &store, const std::set<int> &tiles);
/* the selected tiles' foreground as a table */
void table_form(Editor &ed, const MapData &map, const std::set<int> &tiles);

#endif
