/*
 * PickupOrder (game/npc/orders/order.h): pick up the item on the spot.
 */
#ifndef OPENMERC_NPC_ORDERS_ACTION_PICKUP_PICKUP_ORDER_H
#define OPENMERC_NPC_ORDERS_ACTION_PICKUP_PICKUP_ORDER_H

#include "game/npc/orders/action/action_order.h"

class PickupOrder final : public ActionOrder {
  protected:
    int task() const override
    {
        return 29; /* drv_pickup */
    }
    const Action &action() const override;
};

#endif
