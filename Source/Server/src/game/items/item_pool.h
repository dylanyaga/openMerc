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
 * The item pool: where new items go in game().world.items. A short list of item
 * numbers known to be free is kept, so most new items don't need a search;
 * when the list has run out, the next search refills it from the start of
 * the array.
 *
 * One ItemPool belongs to the Game (game().item_pool). Item::create()
 * (game/characters/creation.cpp) takes its numbers from it.
 */
#ifndef OPENMERC_ITEM_POOL_H
#define OPENMERC_ITEM_POOL_H

class Item; /* core/entity.h */

class ItemPool {
  public:
    /* the free list from the items as they are now (start-up) */
    void init(void);

    /* a free item number, now no longer on the list; none (0) when
	   game().world.items is full. The item stays USE_EMPTY: the caller fills it. */
    Item take(void);

  private:
    static constexpr int MAXFREE = 32;

    Item fill();

    int free_[MAXFREE] = {}; /* free item numbers, 0 = no entry */
};

#endif
