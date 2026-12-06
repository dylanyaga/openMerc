/*
 * PurpleWeaponKind (game/items/kinds/god_weapon/purple_weapon/purple_weapon_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/god_weapon/purple_weapon/purple_weapon_kind.h"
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

bool PurpleWeaponKind::serves(Character c) const
{
    return c.is_purple();
}
