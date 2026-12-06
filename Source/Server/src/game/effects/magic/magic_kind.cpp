/*
 * MagicKind's tick (game/effects/magic/magic_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/magic/magic_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* the magic sparkles (evil, good, the caster's): 8 ticks, the stage in
   the tile's bits from shift on */
void MagicKind::tick(Effect fx) const
{
    fx->duration++;
    Tile t = fx_tile(fx);
    if (fx->duration == 8) {
        fx->used = USE_EMPTY;
        t->flags &= ~gfx();
    } else {
        t->flags &= ~gfx();
        t->flags |= ((unsigned long long)fx->duration) << shift();
    }
}
