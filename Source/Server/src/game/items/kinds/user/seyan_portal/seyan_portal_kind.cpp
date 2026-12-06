/*
 * SeyanPortalKind (game/items/kinds/user/seyan_portal/seyan_portal_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/seyan_portal/seyan_portal_kind.h"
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

int SeyanPortalKind::use_by(Character c, Item it) const
{
    int in2;
    if (c->kindred & KIN_SEYAN_DU) {
        c.log(0, "You're already Seyan'Du, aren't you?\n");
    } else {
        c.log(0, "The Seyan'Du welcome you among their ranks, %s!\n", c->name);
        if (c->kindred & KIN_MALE) {
            god_racechange(c, CT_SEYANDU_M);
        } else {
            god_racechange(c, CT_SEYANDU_F);
        }

        in2 = Item::create(IT_SEYANSWORD).nr();
        c.take(Item(in2));
        SeyanSwordData(Item(in2)).set_owner(c.nr());
    }

    if ((in2 = c->citem) && !(in2 & 0x80000000) && (Item(in2)->flags & IF_LABYDESTROY)) {
        c->citem = 0;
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

    c.show_effect(FX_GOODMAGIC);
    c.transfer_to(TeleportData(it).x(), TeleportData(it).y());
    c.show_effect(FX_GOODMAGIC);

    return 1;
}
