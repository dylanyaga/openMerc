/*
 * UseOrder (game/npc/orders/action/use/use_order.h).
 */
#include "core/server.h"
#include "game/npc/orders/action/use/use_order.h"
#include "game/actions/action.h"

const Action &UseOrder::action() const
{
    return *action_by_code(ACT_USE);
}
