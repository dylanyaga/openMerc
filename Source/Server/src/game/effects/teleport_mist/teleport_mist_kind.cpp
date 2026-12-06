/*
 * TeleportMistKind's tick (game/effects/teleport_mist/teleport_mist_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/teleport_mist/teleport_mist_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* FX_TELEPORTMIST: death mist */
void TeleportMistKind::tick(Effect fx) const
{
    fx->duration++;
    Tile t = fx_tile(fx);
    if (fx->duration == 19) {
        fx->used = 0;
        t->flags &= ~MF_GFX_DEATH;
    } else {
        t->flags &= ~MF_GFX_DEATH;
        t->flags |= ((unsigned long long)fx->duration) << 40;
    }
}
