/*
 * GiveOrder (game/npc/orders/action/give/give_order.h).
 */
#include "core/server.h"
#include "game/npc/orders/action/give/give_order.h"
#include "game/actions/action.h"

const Action &GiveOrder::action() const
{
    return *action_by_code(ACT_GIVE);
}
