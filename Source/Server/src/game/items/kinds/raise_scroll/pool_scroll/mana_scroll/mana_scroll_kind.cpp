/*
 * ManaScrollKind (game/items/kinds/raise_scroll/pool_scroll/mana_scroll/mana_scroll_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/raise_scroll/pool_scroll/mana_scroll/mana_scroll_kind.h"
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

const Stat &ManaScrollKind::stat() const
{
    static const ManaStat mana;
    return mana;
}
