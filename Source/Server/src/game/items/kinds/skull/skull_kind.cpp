/*
 * SkullKind (game/items/kinds/skull/skull_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/skull/skull_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

int SkullKind::use(Character c, Item it) const
{
    int group, n, cnt, m, tmp, in2, maxcnt;

    group = SkullData(it).group();
    tmp = SkullData(it).template_nr();
    maxcnt = SkullData(it).max();

    for (n = 3; n < 10; n++) {
        if ((m = it.data(n)) == 0) {
            break;
        }
        if ((in2 = Tile(m)->it) == 0) {
            return 0;
        }
        if (Item(in2)->driver != IDR_MINEWALLFAST) {
            return 0;
        }
    }

    for (n = 1, cnt = 0; n < MAXCHARS; n++) {
        if (Character(n)->used == USE_ACTIVE && !Character(n).is_body() && Character(n).data(CHD_GROUP) == group) {
            cnt++;
        }
    }

    if (cnt > maxcnt) {
        return 0;
    }

    Character monster = Npc::spawn(tmp, 0);
    if (!monster.place_near(it->x, it->y)) {
        xlog("mine_respawn (%d,%d): drop_char failed", it->x, it->y);
        monster->used = USE_EMPTY;
        return 0;
    }

    monster.update();

    return 1;
}
