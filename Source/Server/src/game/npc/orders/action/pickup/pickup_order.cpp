/*
 * PickupOrder (game/npc/orders/action/pickup/pickup_order.h).
 */
#include "core/server.h"
#include "game/npc/orders/action/pickup/pickup_order.h"
#include "game/actions/action.h"

const Action &PickupOrder::action() const
{
    return *action_by_code(ACT_PICKUP);
}
