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
 * The autowalk compass (modern layout): four squares that start walking in a
 * direction (client().input.xmove) like the classic squares at the world's
 * corners. Autowalk is the click and what is hovered (client().autowalk);
 * autowalk_view.cpp draws it.
 */
#ifndef OPENMERC_AUTOWALK_H
#define OPENMERC_AUTOWALK_H

#include "game/panel.h"

class Autowalk {
  public:
    int hover = -1; /* the square under the mouse, -1 = none */

    /* 1 = the click was the compass's */
    int mouse(int x, int y, int state);

    /* the squares: North, East, West, South; xmove's values for them (the
       classic squares at the world's corners: input.cpp mouse_mapbox) */
    static constexpr int dir[4] = {1, 4, 2, 3};
};

extern const Panel autowalk_panel;

#endif
