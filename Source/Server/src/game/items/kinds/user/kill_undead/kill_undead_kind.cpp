/*
 * KillUndeadKind (game/items/kinds/user/kill_undead/kill_undead_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/kill_undead/kill_undead_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/items/item_ticker.h"

int KillUndeadKind::use_by(Character c, Item it) const
{
    int x, y, co;
    if (c->worn[WN_RHAND] != (unsigned int)it.nr()) {
        return 0;
    }

    c.show_effect(FX_CASTERMAGIC);

    for (y = c->y - 8; y < c->y + 8; y++) {
        if (y < 1 || y >= MAPY) {
            continue;
        }
        for (x = c->x - 8; x < c->x + 8; x++) {
            if (x < 1 || x >= MAPX) {
                continue;
            }
            if ((co = Tile::at(x, y)->ch) != 0) {
                if (Character(co).has(CF_UNDEAD)) {
                    Character(co).hurt(c, 500, 2);
                    Character(co).show_effect(FX_EVILMAGIC);
                }
            }
        }
    }

    c.damage_worn(WN_RHAND, 500);

    return 1;
}
