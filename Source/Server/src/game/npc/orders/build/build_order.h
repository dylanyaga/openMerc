/*
 * BuildOrder (game/npc/orders/order.h): the build codes (DR_SINGLEBUILD,
 * DR_AREABUILD1/2) only say which build mode a builder's clicks are in
 * (command_parser.cpp); as an order they do nothing.
 */
#ifndef OPENMERC_NPC_ORDERS_BUILD_BUILD_ORDER_H
#define OPENMERC_NPC_ORDERS_BUILD_BUILD_ORDER_H

#include "game/npc/orders/order.h"

class BuildOrder final : public Order {
  protected:
    void follow(Character) const override
    {}
};

#endif
