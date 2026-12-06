/*
 * Shop: trading with a merchant, or looting a body, through the shop
 * window. A handle on the merchant or the body (no state of its own).
 */
#ifndef OPENMERC_GAME_SHOP_H
#define OPENMERC_GAME_SHOP_H

#include "core/entity/character/character.h"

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

  private:
    Character keeper_;
};

#endif
