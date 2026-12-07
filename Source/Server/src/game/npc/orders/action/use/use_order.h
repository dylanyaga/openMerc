/*
 * UseOrder (game/npc/orders/order.h): use the item on the spot (again and again at a mine wall).
 */
#ifndef OPENMERC_NPC_ORDERS_ACTION_USE_USE_ORDER_H
#define OPENMERC_NPC_ORDERS_ACTION_USE_USE_ORDER_H

#include "game/npc/orders/action/action_order.h"

class UseOrder final : public ActionOrder {
  protected:
    int task() const override
    {
        return 31; /* drv_use */
    }
    const Action &action() const override;
};

#endif
