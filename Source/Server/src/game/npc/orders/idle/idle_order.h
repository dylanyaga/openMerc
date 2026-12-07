/*
 * IdleOrder (game/npc/orders/order.h): no order; an NPC's brain chooses
 * what to do (its low()); a player or usurped character waits.
 */
#ifndef OPENMERC_NPC_ORDERS_IDLE_IDLE_ORDER_H
#define OPENMERC_NPC_ORDERS_IDLE_IDLE_ORDER_H

#include "game/npc/orders/order.h"

class IdleOrder final : public Order {
  protected:
    /* times the brain itself (task 27, npc_driver), only for an NPC */
    void follow(Character c) const override;
};

#endif
