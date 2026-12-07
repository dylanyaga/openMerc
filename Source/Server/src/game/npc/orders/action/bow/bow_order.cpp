/*
 * BowOrder (game/npc/orders/action/bow/bow_order.h).
 */
#include "core/server.h"
#include "game/npc/orders/action/bow/bow_order.h"
#include "game/actions/action.h"

const Action &BowOrder::action() const
{
    return *action_by_code(ACT_BOW);
}
