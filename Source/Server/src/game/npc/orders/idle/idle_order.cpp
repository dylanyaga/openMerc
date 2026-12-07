/*
 * IdleOrder (game/npc/orders/idle/idle_order.h).
 */
#include "core/server.h"
#include "game/npc/orders/idle/idle_order.h"
#include "app/game.h"
#include "game/npc/brains/npc_brain.h"

void IdleOrder::follow(Character c) const
{
    if (c.has(CF_PLAYER | CF_USURP)) {
        return;
    }
    unsigned long long prof = game().profiler.start();
    if (Npc npc = c.as_npc()) { /* bodies don't act: always one */
        npc_brain(npc).low(npc);
    }
    game().profiler.stop(27, prof);
}
