/*
 * TombRiseKind's tick (game/effects/tomb_rise/tomb_rise_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/tomb_rise/tomb_rise_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* FX_TOMB: tomb stone */
void TombRiseKind::tick(Effect fx) const
{
    fx->duration++;
    if (fx->duration == 29) {
        fx->used = USE_EMPTY;

        Character dead(fx.data(FXD_CHAR));

        Tile t = fx_tile(fx);
        t->flags &= ~MF_GFX_TOMB;
        t->flags &= ~MF_MOVEBLOCK;

        Item tomb = Item::create(IT_TOMBSTONE);
        TombData(tomb).set_body(dead.nr());
        if (dead.data(CHD_BODY_PLAYER)) {
            tomb->max_age[0] *= 4;
        }

        Character killer(fx.data(FXD_KILLER));
        format_text(tomb->description, "Here rests %s, killed by %s on the %d%s%s%s%s day of the Year %d.",
                    dead->reference, killer ? killer->reference : "unknown causes", globals()->mdday,
                    globals()->mdday == 1 ? "st" : "", globals()->mdday == 2 ? "nd" : "",
                    globals()->mdday == 3 ? "rd" : "", globals()->mdday > 3 ? "th" : "", globals()->mdyear);
        tomb.drop_at(fx.data(FXD_X), fx.data(FXD_Y));
        dead->x = tomb->x;
        dead->y = tomb->y;

        chlog(dead.nr(), "grave done");
    } else {
        Tile t = fx_tile(fx);
        t->flags &= ~MF_GFX_TOMB;
        t->flags |= ((unsigned long long)fx->duration) << 35;
    }
}
