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
 * Smooth movement between server ticks (the game runs 18 ticks a second; the GPU renderer draws at the
 * display's rate). Each applied tick leaves the world copy in its new state; the picture of the new state
 * is reached over the tick's time: a sub-frame at fraction f (0 = the old state, 1 = the new one) shifts
 * the camera and every character by (1 - f) of what they moved. Positions are kept in absolute pixels
 * (the tile's world position through the isometric formula plus the animation offset), so a character
 * stepping from one tile to the next glides across the border and the camera follows the player.
 * The game logic is untouched: this only moves already gathered draw items.
 */
#ifndef OPENMERC_INTERP_H
#define OPENMERC_INTERP_H

#include <unordered_map>

class ClientMap;
struct DrawList;

struct Interp {
    struct Pos {
        int x = 0, y = 0;
    };
    bool ready = false; /* two states are known */
    Pos cam_prev, cam_cur;
    std::unordered_map<int, Pos> prev, cur; /* character number -> absolute pixel position */

    /* a tick was applied: the current state becomes the previous one, the map's the current one */
    void advance(const ClientMap &map);
    /* move the draw items for fraction f of the way from the previous state to the current one (f >= 1: none) */
    void apply(DrawList &list, float f) const;
    /* the shift of a character (0: the tile's own things), f < 1 */
    void shift(int ch, float f, int *dx, int *dy) const;
};

#endif
