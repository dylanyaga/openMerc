/*
 * RespawnTimerKind's tick (game/effects/respawn_timer/respawn_timer_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/respawn_timer/respawn_timer_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* FX_RESPAWNTIMER: timer for character respawn */
void RespawnTimerKind::list_details(Effect fx, char *buf, int size) const
{
    snprintf(buf, size, "(%d,%d t=%d)", fx->data[FXD_X], fx->data[FXD_Y], fx->data[FXD_TEMPLATE]);
}

void RespawnTimerKind::tick(Effect fx) const
{
    if (fx->duration) {
        fx->duration--;
    }
    if (fx->duration == 0 && fx_tile(fx).can_enter()) {
        fx_tile(fx)->flags |= MF_MOVEBLOCK;
        fx->type = FX_RESPAWNMIST;
    }
}
