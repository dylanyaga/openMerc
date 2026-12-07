/*
 * TurnOrder (game/npc/orders/order.h): face the spot (misc_target1/2),
 * then the order ends; no direction to it (its own tile) fails.
 */
#ifndef OPENMERC_NPC_ORDERS_TURN_TURN_ORDER_H
#define OPENMERC_NPC_ORDERS_TURN_TURN_ORDER_H

#include "game/npc/orders/order.h"

class TurnOrder final : public Order {
  protected:
    void follow(Character c) const override;
    int task() const override
    {
        return 34; /* drv_turn */
    }
};

#endif
