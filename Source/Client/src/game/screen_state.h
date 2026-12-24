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
 * The game screen's own state between frames (the views draw it,
 * the mouse and the keys change it): the lists' scroll positions and the skill list's
 * order, the attribute and skill points being raised, the worn slots a
 * two-handed weapon blocks, the look the player asked for, the tile under
 * the mouse and the world's drawing offset.
 */
#ifndef OPENMERC_CLIENT_SCREEN_STATE_H
#define OPENMERC_CLIENT_SCREEN_STATE_H

#include "Common/sizes.h"
#include "game/draw_list.h"

struct ScreenState {
    unsigned int inv_pos = 0;   /* the backpack's scroll position */
    unsigned int skill_pos = 0; /* the skill list's scroll position */

    int noshop = 0; /* the shop window was closed by the player */

    unsigned int look_timer = 0; /* frames left to show the look */

    int tile_x = -1, tile_y = -1, tile_type = -1; /* the world tile under the mouse */
    int xoff = 0, yoff = 0;                       /* the world's drawing offset (the player's step) */

    float interp_f = 1; /* how far between the previous tick's state and this one this draw is (1 = at it) */

    int mapped = -1; /* the tick (WorldCopy::ticker) whose tiles are on the minimap */
    int lit = -1;    /* the tick the light was last worked out for */

    DrawList draw_list; /* what the world view shows this frame (gather_world) */
};

#endif
