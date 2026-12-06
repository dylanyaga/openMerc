/*
 * MagicPortalKind (game/items/kinds/user/magic_portal/magic_portal_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/magic_portal/magic_portal_kind.h"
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

/* out of the labyrinth */
int MagicPortalKind::use_by(Character c, Item it) const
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

    c.show_effect(FX_GOODMAGIC);
    c.transfer_to(TeleportData(it).x(), TeleportData(it).y());
    c.show_effect(FX_GOODMAGIC);

    if ((in2 = c.hand().item().nr()) && (Item(in2)->flags & IF_LABYDESTROY)) {
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }
    for (auto [slot, item] : c.inventory()) {
        if (item->flags & IF_LABYDESTROY) {
            c->item[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }
    for (auto [slot, item] : c.worn()) {
        if (item->flags & IF_LABYDESTROY) {
            c->worn[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }

    if (c->kindred & KIN_PURPLE) {
        c->temple_x = c->tavern_x = 558;
        c->temple_y = c->tavern_y = 542;
    } else if (c.is_staff()) {
        c->temple_x = c->tavern_x = 813;
        c->temple_y = c->tavern_y = 165;
    } else {
        c->temple_x = c->tavern_x = 512;
        c->temple_y = c->tavern_y = 512;
    }

    return 1;
}
