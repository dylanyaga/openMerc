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

/* the free places in the table, from its start, as many as fit; the last one found */
Item ItemPool::fill()
{
    int count = 0;
    Item last;

    for (int n = 1; n < MAXITEM && count < MAXFREE; n++) {
        if (const Item it(n); it->used == USE_EMPTY) {
            free_[count++] = n;
            last = it;
        }
    }
    return last;
}

void ItemPool::init(void)
{
    bzero(free_, sizeof(free_));
    fill();
}

Item ItemPool::take(void)
{
    for (int n = 0; n < MAXFREE; n++) {
        if (const Item it(free_[n]); it && it->used == USE_EMPTY) {
            free_[n] = 0;
            return it;
        }
    }
    return fill();
}
