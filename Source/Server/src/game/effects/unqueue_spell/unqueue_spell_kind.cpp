/*
 * UnqueueSpellKind's tick (game/effects/unqueue_spell/unqueue_spell_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/unqueue_spell/unqueue_spell_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* FX_UNQUEUESPELL: remove queued spell flags */
void UnqueueSpellKind::tick(Effect fx) const
{
    fx->duration--;
    if (fx->duration < 1) {
        fx->used = USE_EMPTY;
        Character(fx.data(FXD_SPELL_CHAR))->data[CHD_QUEUEDSPELLS] &= ~fx.data(FXD_SPELL_BITS);
    }
}
