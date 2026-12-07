/*
 * BowOrder (game/npc/orders/order.h): bow towards the spot.
 */
#ifndef OPENMERC_NPC_ORDERS_ACTION_BOW_BOW_ORDER_H
#define OPENMERC_NPC_ORDERS_ACTION_BOW_BOW_ORDER_H

#include "game/npc/orders/action/action_order.h"

class BowOrder final : public ActionOrder {
  protected:
    int task() const override
    {
        return 32; /* drv_bow */
    }
    const Action &action() const override;
};

#endif
