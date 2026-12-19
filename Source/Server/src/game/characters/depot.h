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
 * Depot: a player's bank depot, its 62 slots (struct character depot[]),
 * the rent for them and the bank's forced sales. A handle on the owner (no
 * state of its own).
 */
#ifndef OPENMERC_GAME_DEPOT_H
#define OPENMERC_GAME_DEPOT_H

#include "core/entity/character.h"
#include "core/entity/item.h"

class Depot {
  public:
    explicit Depot(Character owner) : owner_(owner)
    {}

    /* what storing the item costs per Astonian day, in silver (was
       do_depot_cost) */
    static int cost(Item it);
    /* the rent for everything in the depot (was get_depot_cost) */
    int rent() const;
    /* put the item into the first free slot; false if the depot is full
       (was do_add_depot) */
    bool add(Item it) const;
    /* pay the rent from the bank account; while it doesn't reach, the bank
       sells the cheapest item for half its value (was do_pay_depot) */
    void pay_rent() const;
    /* c (the owner, in a bank or a god) clicks slot nr: with an item in
       hand, deposit it; else 0..61 take the item out, 62 and up describe
       slot nr-62 (was do_depot_char) */
    void use(Character c, int nr) const;
    /* the item in slot nr, if c may open the depot (as use checks); none
       otherwise. Changes nothing */
    Item item_at(Character c, int nr) const;
    /* send c (the owner, in a bank or a god) the depot window (was
       do_look_depot) */
    void show(Character c) const;

  private:
    Character owner_;
};

#endif
