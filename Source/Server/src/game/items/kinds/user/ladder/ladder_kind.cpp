/*
 * LadderKind (game/items/kinds/user/ladder/ladder_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/ladder/ladder_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/area.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"

int LadderKind::use_by(Character c, Item it) const
{
    c.transfer_to(it->x + LadderData(it).dx(), it->y + LadderData(it).dy());

    return 1;
}
