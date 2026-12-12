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
 * ItemTicker (game().item_ticker): the items' tick (Game::tick_world).
 * Each tick it looks at four map rows (round the map in 256 ticks): items
 * that reactivate, expire or age where they lie, spider webs and greenling
 * balls that make their monsters; and it sweeps 256 item numbers for
 * lost and broken items (round all items, then counting them into
 * globals()->item_cnt). age_carried() ages what a player carries and
 * wears (Character::regenerate, once a tick per active player).
 */
#ifndef OPENMERC_ITEM_TICKER_H
#define OPENMERC_ITEM_TICKER_H

class Character;

class ItemTicker {
  public:
    void tick(void);
    void age_carried(Character c);

  private:
    void expire_row(void);
    void sweep(void);

    int row = 0;                     /* the next map row expire_row() looks at */
    int sweep_from = 0, counted = 0; /* sweep(): the next item number, items counted so far */
    int carried_clock = 0;           /* age_carried(): calls so far (some items age every 4th) */
};

/* (from the old funcs.h) */
int item_age(int in);

#endif
