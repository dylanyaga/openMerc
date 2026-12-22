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
 * The world's tiles on the canvas and back. A tile is a diamond 32 wide and 16
 * high; x + 1 is half a tile right and down, y + 1 half a tile right and up.
 * What stands on a tile is drawn upwards from the diamond's lower tip.
 */
#ifndef OPENMERC_CLIENT_ISO_H
#define OPENMERC_CLIENT_ISO_H

#include "Common/sizes.h"
#include "game/layout.h"

/* the canvas column of tile 0,0 of the window before the world's own offset: the layout's view_x was made for a
   window 34 tiles wide, and a wider one reaches further left */
inline int iso_left(const Layout &l)
{
    return l.view_x - (TILEX - 34) / 2 * 32;
}

/* the middle of the lower edge of what stands on tile x, y of the window; xoff, yoff: the world's offset (it follows
   the player's step within his tile) */
inline ui_point iso_foot(const Layout &l, int x, int y, int xoff, int yoff)
{
    return {16 * (x + y) + 32 + iso_left(l) + xoff, 8 * (x - y) + l.view_y + yoff};
}

/* the world's offset while the player stands still: a tile to the left of its place */
inline constexpr int WORLD_XOFF = -176;

/* the tile under a canvas point then, in 32nds of a tile */
inline ui_point iso_tile32(const Layout &l, int cx, int cy)
{
    const int across = cx + 160 - iso_left(l), down = 2 * (cy + 8 - l.view_y);

    return {across + down, across - down};
}

#endif
