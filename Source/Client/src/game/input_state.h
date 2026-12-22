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
 * What the mouse is over and what the player has picked (main.cpp,
 * input.cpp; engine.cpp draws it): the mouse on the canvas, the cursor's
 * kind, the highlighted part of a panel, the selected character, the last
 * skill right-clicked and the autowalk direction.
 */
#ifndef OPENMERC_CLIENT_INPUT_STATE_H
#define OPENMERC_CLIENT_INPUT_STATE_H

#include "core/client.h" /* CT_NONE */

struct InputState {
    int mx = 0, my = 0;           /* the mouse on the canvas (main.cpp) */
    int mouse_x = 0, mouse_y = 0; /* the mouse when the world was last clicked or moved over (input.cpp) */
    int cursor_type = CT_NONE;    /* the cursor's kind (CT_*) */
    int hightlight = 0;           /* the panel part under the mouse (HL_*) */
    int hightlight_sub = 0;       /* which one of it */
    bool ui_press = false; /* the left or right button went down on the interface: the release is not the world's */
    int selected_char = 0; /* the character selected (its number), 0 = none */
    int last_skill = -1;   /* the skill last right-clicked, for the user buttons; -1 = none */
    int xmove = 0;         /* autowalk: 0 off, 1 N, 4 E, 2 W, 3 S */
};

#endif
