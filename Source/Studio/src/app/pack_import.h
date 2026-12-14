/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The sprite chooser's "Import from a graphics pack": pick a folder with the original game's (or another Astonia
   client's) gx00/pnglib files or loose pictures, tick the sprites to take, import them as new sprites. */
#ifndef STUDIO_PACK_IMPORT_H
#define STUDIO_PACK_IMPORT_H

#include "app/item_panel.h"

/* draws the section (a collapsing header); calls choice.imported for each sprite made. Returns the first number
   made, or 0. */
int pack_import(const SpriteChoice &choice);

#endif
