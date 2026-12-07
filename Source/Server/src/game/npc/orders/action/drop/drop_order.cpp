/*
 * DropOrder (game/npc/orders/action/drop/drop_order.h).
 */
#include "core/server.h"
#include "game/npc/orders/action/drop/drop_order.h"
#include "game/actions/action.h"

const Action &DropOrder::action() const
{
    return *action_by_code(ACT_DROP);
}
