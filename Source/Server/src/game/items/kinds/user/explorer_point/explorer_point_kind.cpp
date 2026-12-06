/*
 * ExplorerPointKind (game/items/kinds/user/explorer_point/explorer_point_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/explorer_point/explorer_point_kind.h"
#include "game/items/item_data.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app/game_log.h"
#include "core/helper.h"
#include "game/area.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"

void ExplorerPointKind::describe_more(Character cn, Item it) const
{
    int percent;

    percent = min(100u, 100 * (cn->points_tot / 10) / (ExploreData(it).exp() + 1));

    if (percent < 50) {
        cn.log(2, "You sense that it's too early in your career to touch this pole.\n");
    } else if (percent < 70) {
        cn.log(2, "You sense that it's a bit early in your career to touch this pole.\n");
    }
}

int ExplorerPointKind::use_by(Character c, Item it) const
{
    int exp;

    if (!(c.data(CHD_EXPLORE1ST + 0) & ExploreData(it).flags(0)) &&
        !(c.data(CHD_EXPLORE1ST + 1) & ExploreData(it).flags(1)) &&
        !(c.data(CHD_EXPLORE1ST + 2) & ExploreData(it).flags(2)) &&
        !(c.data(CHD_EXPLORE1ST + 3) & ExploreData(it).flags(3))) {
        c->data[CHD_EXPLORE1ST + 0] |= ExploreData(it).flags(0);
        c->data[CHD_EXPLORE1ST + 1] |= ExploreData(it).flags(1);
        c->data[CHD_EXPLORE1ST + 2] |= ExploreData(it).flags(2);
        c->data[CHD_EXPLORE1ST + 3] |= ExploreData(it).flags(3);

        c.log(0, "You found a new exploration point!\n");
        c->luck += 10;

        exp = ExploreData(it).exp() / 2 + RANDOM(ExploreData(it).exp()); // some randomness
        exp = min(c->points_tot / 10, exp);                              // not more than 10% of total experience
        exp += RANDOM(exp / 10 + 1); // some more randomness (needs +1 to avoid division by zero)

        xlog("exp point giving %d (%d) exp, char has %d exp", exp, ExploreData(it).exp(), c->points_tot);
        c.give_exp(exp, 0, -1);

    } else {
        c.log(1, "Hmm. Seems somewhat familiar. You've been here before...\n");
    }

    return 1;
}
