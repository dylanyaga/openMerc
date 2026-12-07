/*
 * The orders by code (misc_action), and Order::run() (game/npc/orders/order.h).
 */
#include "core/server.h"
#include "game/npc/orders/order.h"
#include "app/game.h"
#include "game/npc/orders/idle/idle_order.h"
#include "game/npc/orders/turn/turn_order.h"
#include "game/npc/orders/build/build_order.h"
#include "game/npc/orders/action/drop/drop_order.h"
#include "game/npc/orders/action/pickup/pickup_order.h"
#include "game/npc/orders/action/give/give_order.h"
#include "game/npc/orders/action/use/use_order.h"
#include "game/npc/orders/action/bow/bow_order.h"
#include "game/npc/orders/action/wave/wave_order.h"

namespace {

const IdleOrder idle_order;
const DropOrder drop_order;
const PickupOrder pickup_order;
const GiveOrder give_order;
const UseOrder use_order;
const BowOrder bow_order;
const WaveOrder wave_order;
const TurnOrder turn_order;
const BuildOrder build_order;

/* by code (misc_action, DR_*); the three build codes share one */
const Order *const orders[] = {&idle_order, &drop_order, &pickup_order, &give_order,  &use_order,  &bow_order,
                               &wave_order, &turn_order, &build_order,  &build_order, &build_order};
static_assert(DR_IDLE == 0 && DR_DROP == 1 && DR_PICKUP == 2 && DR_GIVE == 3 && DR_USE == 4 && DR_BOW == 5 &&
                      DR_WAVE == 6 && DR_TURN == 7 && DR_SINGLEBUILD == 8 && DR_AREABUILD1 == 9 && DR_AREABUILD2 == 10,
              "orders[] follows the DR_ codes");

} // namespace

void Order::run(Character c) const
{
    if (int t = task()) {
        unsigned long long prof = game().profiler.start();
        follow(c);
        game().profiler.stop(t, prof);
    } else {
        follow(c);
    }
}

const Order *order_by_code(int code)
{
    return code >= 0 && code < (int)ARRAYSIZE(orders) ? orders[code] : nullptr;
}
