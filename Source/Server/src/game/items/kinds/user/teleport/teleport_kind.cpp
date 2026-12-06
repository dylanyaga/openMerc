/*
 * TeleportKind (game/items/kinds/user/teleport/teleport_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/teleport/teleport_kind.h"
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

int TeleportKind::use_by(Character c, Item it) const
{
    int in2;
    if (it->flags & IF_USEACTIVATE && !(it->active)) {
        return 1;
    }

    if ((in2 = c.hand().item().nr()) && is_nolab_item(in2)) {
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }

    for (auto [slot, item] : c.inventory()) {
        if (is_nolab_item(item.nr())) {
            c->item[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }

    for (auto [slot, item] : c.spells()) {
        if (item->temp == SK_RECALL) {
            c->spell[slot] = 0;
            item->used = USE_EMPTY;
        }
    }

    if (TeleportData(it).lab()) // lab-solved teleport
    {
        return c.use_labtransfer(TeleportData(it).lab(), TeleportData(it).labexp());
    } else {
        c.show_effect(FX_GOODMAGIC);
        c.transfer_to(TeleportData(it).x(), TeleportData(it).y());
        c.show_effect(FX_GOODMAGIC);
    }

    return 1;
}
