/*
 * InjuredKind's tick (game/effects/injured/injured_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/injured/injured_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* FX_INJURED: remove injury flag from map */
void InjuredKind::tick(Effect fx) const
{
    fx->duration--;
    if (fx->duration == 0) {
        fx->used = USE_EMPTY;
        fx_tile(fx)->flags &= ~(MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2);
    }
}
