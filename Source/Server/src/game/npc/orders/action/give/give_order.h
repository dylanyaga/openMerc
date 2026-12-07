/*
 * GiveOrder (game/npc/orders/order.h): give the item in the hand to the character in misc_target1.
 */
#ifndef OPENMERC_NPC_ORDERS_ACTION_GIVE_GIVE_ORDER_H
#define OPENMERC_NPC_ORDERS_ACTION_GIVE_GIVE_ORDER_H

#include "game/npc/orders/action/action_order.h"

class GiveOrder final : public ActionOrder {
  protected:
    int task() const override
    {
        return 30; /* drv_give */
    }
    const Action &action() const override;
};

#endif
