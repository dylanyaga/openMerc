/*
 * WaveOrder (game/npc/orders/order.h): wave towards the spot.
 */
#ifndef OPENMERC_NPC_ORDERS_ACTION_WAVE_WAVE_ORDER_H
#define OPENMERC_NPC_ORDERS_ACTION_WAVE_WAVE_ORDER_H

#include "game/npc/orders/action/action_order.h"

class WaveOrder final : public ActionOrder {
  protected:
    int task() const override
    {
        return 33; /* drv_wave */
    }
    const Action &action() const override;
};

#endif
