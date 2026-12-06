/*
 * PoolScrollKind (game/items/kinds/raise_scroll/pool_scroll/pool_scroll_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/raise_scroll/pool_scroll/pool_scroll_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/skills/spell/spell.h"
#include "game/items/item_data.h"
#include "game/skills/ability.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"
#include "game/stat.h"

bool PoolScrollKind::raise(Character c, Item it) const
{
    int am, pts = 0, v, n;

    am = ScrollData(it).amount();

    v = stat().bare(c);
    if (v >= stat().maximum(c)) {
        c.log(0, "You cannot raise %s any higher.\n", pool_name());
        return false;
    }
    c.log(1, "Raised %s by %d.\n", pool_name(), am);
    chlog(c.nr(), "Used scroll to raise %s by %d", pool_name(), am);

    for (n = 0; n < am; n++) {
        pts += stat().cost(n + v, stat().difficulty(c));
    }
    c->points_tot += pts;
    stat().set_bare(c, v + am);

    c.check_new_level();

    return true;
}
