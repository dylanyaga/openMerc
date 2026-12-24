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
 * Shop: trading with a merchant, or looting a body, through the shop
 * window. A handle on the merchant or the body (no state of its own).
 */
#ifndef OPENMERC_GAME_SHOP_H
#define OPENMERC_GAME_SHOP_H

#include "core/entity/character.h"

class Shop {
  public:
    /* keeper: a merchant (CF_MERCHANT) or a body (CF_BODY) */
    explicit Shop(Character keeper) : keeper_(keeper)
    {}

    /* the price of something worth opr for c, by c's barter skill: flag 1
       the merchant sells (at least opr), 0 the merchant buys (at most opr)
       (was barter) */
    static int barter(Character c, int opr, int flag);
    /* c clicks slot nr of the shop window: with an item in hand, sell it;
       else 0..39 buy or take from the inventory, 40..59 take what a body
       wears, 60 what it held, 61 its money; 62 and up describe slot nr-62.
       Then c sees the window again (was do_shop_char) */
    void trade(Character c, int nr) const;
    /* the client asks again what the merchant has, while c's window is open: he sees it, or it closes when he has
       walked away */
    void refresh(Character c) const;
    /* the item slot nr (0..61, as trade names it) shows c, if c may see the
       window at all (the checks trade makes first); none otherwise. Changes
       nothing */
    Item item_at(Character c, int nr) const;
    /* whether c may take what is in this grave: it is his, he was allowed to, or he may fight its owner; true for a
       merchant */
    bool may_search(Character c) const;
    /* whether c sees this thing in it: a quest item is its player's alone, all else who may search */
    bool shows(Character c, Item it) const;
    /* there is a quest item for c in it */
    bool has_quest_item_for(Character c) const;

  private:
    Character keeper_;
};

#endif
