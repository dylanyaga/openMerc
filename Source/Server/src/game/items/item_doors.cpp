/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Doors, levers, locks and the rotating coins. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "app/game.h"

/* the Black Stronghold's star and circle doors open when the four coins in
   front of them show the right part, each turned its own way */
int sub_door_driver(Item door)
{
    unsigned int key = DoorData(door).key();

    if (key == DOOR_KEY_NEVER) {
        return 0;
    }
    if (key == DOOR_KEY_STAR || key == DOOR_KEY_CIRCLE) // star door in black stronghold
    {
        int empty = 0, star = 0, circle = 0;
        static const int loctab[4] = {344487, 343463, 344488, 343464};

        for (int n = 0; n < 4; n++) {
            Item coin = Tile(loctab[n]).item();
            if (!coin) {
                continue;
            }
            if (CoinData(coin).rotation() != (unsigned int)n) {
                continue;
            }

            if (coin->temp == IT_BSCOIN_STAR) {
                star++;
            }
            if (coin->temp == IT_BSCOIN_CIRCLE) {
                circle++;
            }
            if (coin->temp == IT_BSCOIN_EMPTY) {
                empty++;
            }
        }

        if (key == DOOR_KEY_STAR && empty == 3 && star == 1) {
            return 1;
        } else if (key == DOOR_KEY_CIRCLE && empty == 3 && circle == 1) {
            return 1;
        } else {
            return 0;
        }
    }

    return 0;
}
