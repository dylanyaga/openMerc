/*
 * LabyrinthKind (game/items/kinds/user/labyrinth/labyrinth_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/labyrinth/labyrinth_kind.h"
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

int LabyrinthKind::use_by(Character c, Item it) const
{
    int in2, flag = 0;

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

    switch (c.data(CHD_GORGE)) {
    case 0:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(64, 56);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 1:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(95, 207);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 2:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(74, 240);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 3:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(37, 370);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 4:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(114, 390);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 5:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(28, 493);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 6:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(24, 534);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 7:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(118, 667);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 8:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(63, 720);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 9:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(53, 838);
        c.show_effect(FX_GOODMAGIC);
        break;
    case 10:
        c.show_effect(FX_GOODMAGIC);
        flag = c.transfer_to(33, 597);
        c.show_effect(FX_GOODMAGIC);
        break;
    default:
        c.log(0, "You have already solved all existing parts of the labyrinth. Please come back later.\n");
        break;
    }

    if (flag) {
        c->temple_x = c->tavern_x = c->x;
        c->temple_y = c->tavern_y = c->y;
    }

    return 1;
}
