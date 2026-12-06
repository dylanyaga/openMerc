/*
 * ItemAnimKind's tick (game/effects/item_anim/item_anim_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/item_anim/item_anim_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* FX_ITEMANIM: controlled item animation with optional monster creation */
void ItemAnimKind::tick(Effect fx) const
{
    fx->duration--;
    Item it(fx.data(FXD_ANIM_ITEM));
    if (!(fx->duration & 1)) {
        it->status[1]++;
    }

    if (fx->duration == 0) {
        Tile::at(it->x, it->y)->it = 0;
        if (fx.data(FXD_ANIM_MONSTER)) {
            Character monster = Npc::spawn(fx.data(FXD_ANIM_MONSTER), 0);
            monster.place_at(it->x, it->y);
            monster->dir = DX_RIGHTUP;
            monster.reset_status();
        }
        fx->used = USE_EMPTY;
        it->used = USE_EMPTY;
    }
}
