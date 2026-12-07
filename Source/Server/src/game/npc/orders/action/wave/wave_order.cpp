/*
 * WaveOrder (game/npc/orders/action/wave/wave_order.h).
 */
#include "core/server.h"
#include "game/npc/orders/action/wave/wave_order.h"
#include "game/actions/action.h"

const Action &WaveOrder::action() const
{
    return *action_by_code(ACT_WAVE);
}
