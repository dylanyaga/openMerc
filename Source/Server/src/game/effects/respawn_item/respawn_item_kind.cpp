/*
 * RespawnItemKind's tick (game/effects/respawn_item/respawn_item_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/respawn_item/respawn_item_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

static int is_beam(int in)
{
    Item it(in);
    if (!it) {
        return 0;
    }
    if (it->temp != IT_SUPPORTBEAM) {
        return 0;
    }
    if (!it->active) {
        return 0;
    }

    return 1;
}

/* FX_RESPAWNITEM: respawn object */
void RespawnItemKind::tick(Effect fx) const
{
    if (fx->duration) {
        fx->duration--;
    } else {
        int m = fx_tile(fx).nr();
        auto beam_at = [m](int off) {
            return is_beam(Tile(m + off)->it);
        };

        // check if object isnt allowed to respawn (supporting beams for mine)
        if (beam_at(0) || beam_at(-1) || beam_at(1) || beam_at(-MAPX) || beam_at(MAPX) ||

            beam_at(-2) || beam_at(2) || beam_at(-2 * MAPX) || beam_at(2 * MAPX) ||

            beam_at(-1 + 1 * MAPX) || beam_at(1 + 1 * MAPX) || beam_at(-1 - 1 * MAPX) || beam_at(1 - 1 * MAPX) ||

            beam_at(-2 + 1 * MAPX) || beam_at(2 + 1 * MAPX) || beam_at(-2 - 1 * MAPX) || beam_at(2 - 1 * MAPX) ||

            beam_at(-1 + 2 * MAPX) || beam_at(1 + 2 * MAPX) || beam_at(-1 - 2 * MAPX) || beam_at(1 - 2 * MAPX) ||

            beam_at(-2 + 2 * MAPX) || beam_at(2 + 2 * MAPX) || beam_at(-2 - 2 * MAPX) || beam_at(2 - 2 * MAPX)) {
            fx->duration = minutes(15);
            return;
        }
        Tile t(m);
        Item old = t.item();
        t->it = 0;

        Item it = Item::create(fx.data(FXD_TEMPLATE));

        if (!it.drop_at(fx.data(FXD_X), fx.data(FXD_Y))) {
            fx->duration = minutes(1);
            it->used = USE_EMPTY;
            t->it = old.nr();
        } else {
            fx->used = USE_EMPTY;
            if (old) {
                old->used = USE_EMPTY;
            }
            game().visibility.reset_go(fx.data(FXD_X), fx.data(FXD_Y));
        }
    }
}
