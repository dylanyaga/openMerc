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
 * Graves: where one can be, and making room for a dead player's among those of monsters.
 */
#ifndef OPENMERC_GRAVES_H
#define OPENMERC_GRAVES_H

#include "core/entity.h"

/* the thing into the first free slot of the body's backpack (a body is not alive: take() is not for it); false: full */
bool lay_in(Character body, Item it);

/* the tile for the grave of the dead one that lies at `at`: the nearest free one of the twenty-five around; tile 0 for
   none */
Tile tile_for_grave(Character dead, Tile at);

/* Makes room there for the dead one's grave. An empty grave of a monster goes, whatever time it had left; else, of the
   nearly empty ones of monsters, one has its things put into another and goes. false: there is nothing to tidy up */
bool make_room_for_grave(Character dead, Tile at);

/* the stone goes, and the body with all that is still in it; its kind comes back as if it had stayed `left` ticks more */
void take_grave_away(Item stone, int left = 0);

#endif
