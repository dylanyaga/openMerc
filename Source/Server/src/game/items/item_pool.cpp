/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <string.h>

#include "game/items/item_pool.h"
#include "core/server.h"
#include "core/entity.h"

void ItemPool::init(void)
{
    int n, m;

    bzero(free_, sizeof(free_));

    for (m = 0, n = 1; n < MAXITEM; n++) {
        if (Item(n)->used == USE_EMPTY) {
            free_[m++] = n;
            if (m >= MAXFREE) {
                break;
            }
        }
    }
}

Item ItemPool::take(void)
{
    int n, in, m;

    for (n = 0; n < MAXFREE; n++) {
        if ((in = free_[n]) && Item(in)->used == USE_EMPTY) {
            break;
        }
    }
    if (n < MAXFREE) {
        free_[n] = 0;
        return Item(in);
    }

    for (m = in = 0, n = 1; n < MAXITEM; n++) {
        if (Item(n)->used == USE_EMPTY) {
            in = free_[m++] = n;
            if (m >= MAXFREE) {
                break;
            }
        }
    }

    return Item(in);
}
