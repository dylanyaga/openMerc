/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Mining walls. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "app/game.h"
#include "game/effects/effect_kind.h"

// never called (as in the original)
[[maybe_unused]] static int mine_state(int x, int y)
{
    int in;

    in = Tile::at(x, y)->it;
    if (!in) {
        return 0;
    }
    Item wall(in);
    if (wall->driver != IDR_MINEWALL) {
        return 0;
    }

    return MineWallData(wall).state();
}
