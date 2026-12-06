/*
 * RespawnMistKind's tick (game/effects/respawn_mist/respawn_mist_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/respawn_mist/respawn_mist_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* FX_RESPAWNMIST: repawn mist */
void RespawnMistKind::tick(Effect fx) const
{
    fx->duration++;
    Tile t = fx_tile(fx);
    if (fx->duration == 19) {
        fx->used = 0;
        t->flags &= ~MF_GFX_DEATH;
    } else {
        t->flags &= ~MF_GFX_DEATH;
        t->flags |= ((unsigned long long)fx->duration) << 40;
        if (fx->duration == 9) {
            t->flags &= ~MF_MOVEBLOCK;
            if (!Npc::spawn(fx.data(FXD_TEMPLATE), 1).nr() &&
                CharTemplate((int)fx.data(FXD_TEMPLATE)).has(CF_RESPAWN)) {
                fx->type = FX_RESPAWNTIMER;
                fx->duration = minutes(5); // try again every 5 minutes
                t->flags &= ~MF_GFX_DEATH;
            }
        }
    }
}
