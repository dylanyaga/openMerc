/*
 * GodWeaponKind (game/items/kinds/god_weapon/god_weapon_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/god_weapon/god_weapon_kind.h"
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

int GodWeaponKind::use(Character c, Item it) const
{
    if (c->worn[WN_RHAND] != (unsigned int)it.nr()) {
        c.log(0, "%s", not_wielded());
        return 0;
    }

    if (!serves(c)) {
        c.log(0, "%s", how_dare());
        c.log(0, "Your weapon vanished.\n");
        c->worn[WN_RHAND] = 0;
        it->used = USE_EMPTY;
    } else {
        c.log(0, "%s", protected_by());
        c.log(0, "He takes away His weapon and replaces it by a common one.\n");
        c.spell_from_item(it);
        it->used = USE_EMPTY;
        Item common = Item::create(WeaponData(it).replace());
        common->carried = c.nr();
        c->worn[WN_RHAND] = common.nr();
        common->flags |= IF_UPDATE;
    }

    return 1;
}
