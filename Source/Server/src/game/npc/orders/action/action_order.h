/*
 * ActionOrder (game/npc/orders/order.h): an order that is a misc action's
 * follow() (game/actions/action.h): go there, face it, start it.
 */
#ifndef OPENMERC_NPC_ORDERS_ACTION_ACTION_ORDER_H
#define OPENMERC_NPC_ORDERS_ACTION_ACTION_ORDER_H

#include "game/npc/orders/order.h"

class Action;

class ActionOrder : public Order {
  protected:
    void follow(Character c) const final;
    /* the misc action it follows */
    virtual const Action &action() const = 0;
};

#endif
