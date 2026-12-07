/*
 * TurnOrder (game/npc/orders/turn/turn_order.h).
 */
#include "core/server.h"
#include "game/npc/orders/turn/turn_order.h"
#include "game/npc/driver.h"

void TurnOrder::follow(Character c) const
{
    int dir = drv_dcoor2dir(c->misc_target1 - c->x, c->misc_target2 - c->y);
    if (dir == c->dir) {
        c->misc_action = DR_IDLE;
        c->last_action = ERR_SUCCESS;
    } else if (dir != -1) {
        c.act_turn(dir);
    } else {
        c->last_action = ERR_FAILED;
    }
}
