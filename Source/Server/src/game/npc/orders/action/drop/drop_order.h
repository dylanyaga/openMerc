/*
 * DropOrder (game/npc/orders/order.h): drop the item in the hand on the spot.
 */
#ifndef OPENMERC_NPC_ORDERS_ACTION_DROP_DROP_ORDER_H
#define OPENMERC_NPC_ORDERS_ACTION_DROP_DROP_ORDER_H

#include "game/npc/orders/action/action_order.h"

class DropOrder final : public ActionOrder {
  protected:
    int task() const override
    {
        return 28; /* drv_dropto */
    }
    const Action &action() const override;
};

#endif
