/*
 * CampfireKind (game/items/kinds/inert/floor/campfire/campfire_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/inert/floor/campfire/campfire_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"

int CampfireKind::step(Character c, Item it) const
{
    c.log(0, "Outch!\n");

    Item fire = Item::create(IT_BLANK);

    copy_text(fire->name, "Fire");
    copy_text(fire->reference, "fire");
    copy_text(fire->description, "Fire.");

    fire->hp[IB_WORN] = -5000;
    fire->active = fire->duration = 1;
    fire->flags = IF_SPELL | IF_PERMSPELL;
    fire->temp = it->temp;
    fire->sprite[1] = it->sprite[1];

    c.add_spell(fire);

    return 0;
}

void CampfireKind::step_off(Character c, Item it) const
{
    int n, in2;

    for (n = 0; n < MAXSPELL; n++) {
        if ((in2 = c->spell[n]) && Item(in2)->temp == it->temp) {
            break;
        }
    }
    if (n == 20) {
        return;
    }

    Item(in2)->used = USE_EMPTY;
    c->spell[n] = 0;
}
