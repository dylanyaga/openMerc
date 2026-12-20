/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* All of a character's animations at once, playing: a row for each way it can face, a column for each thing it does,
   then the turns. The wizard checks new pictures with it, the Art workspace shows added characters. */
#ifndef STUDIO_CHAR_GRID_H
#define STUDIO_CHAR_GRID_H

#include <functional>
#include "gfx/sprite_store.h"
#include "imgui.h"

/* the picture at an offset from the character's first one, nullptr when there is none */
using CharFrames = std::function<const Sprite *(int offset)>;

/* a picture standing on the box's bottom middle at the grid's size, cut off at the box */
void draw_figure(const Sprite &s, ImVec2 p0, ImVec2 p1);

/* `selected` = the chosen animation (index into character_runs, -1 = none); true when another was clicked */
bool char_grid(const CharFrames &frame, int &selected);

#endif
