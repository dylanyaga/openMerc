/*
 * ActionOrder (game/npc/orders/action/action_order.h).
 */
#include "core/server.h"
#include "game/npc/orders/action/action_order.h"
#include "game/actions/action.h"

void ActionOrder::follow(Character c) const
{
    action().follow(c);
}
