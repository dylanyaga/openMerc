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
 * The light on the floor: at every corner of the tiles' grid the average of
 * the seen tiles round it, so that it runs smoothly from one tile to the next
 * (the server tells whole levels a tile). Worked out once per tick; the draw
 * list reads it for every frame.
 */
#ifndef OPENMERC_CLIENT_FLOOR_LIGHT_H
#define OPENMERC_CLIENT_FLOOR_LIGHT_H

#include "core/common.h"
#include "game/client_map.h"

class FloorLight {
  public:
    void update(const ClientMap &map);

    /* the light level (0 bright .. 15 dark) at the grid corner between the tiles x - 1, y - 1 and x, y of the window
       (0..TILEX, 0..TILEY); own where no tile round it is seen */
    unsigned char at(int x, int y, int own) const
    {
        const unsigned char level = level_[x + y * (TILEX + 1)];

        return level == UNSEEN ? (unsigned char)own : level;
    }

    /* the same anywhere on the floor, x and y in tiles with their fractions: as the floor there is drawn */
    float between(float x, float y, int own) const;

  private:
    static constexpr unsigned char UNSEEN = 255;
    unsigned char level_[(TILEX + 1) * (TILEY + 1)] = {};
};

#endif
