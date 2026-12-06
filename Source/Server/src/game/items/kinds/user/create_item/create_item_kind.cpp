/*
 * CreateItemKind (game/items/kinds/user/create_item/create_item_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/create_item/create_item_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"

int CreateItemKind::use_by(Character c, Item it) const
{
    int n;
    if (it->active) {
        return 0;
    }

    n = CreateData(it).template_nr();

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    Item made = Item::create(n);

    if (!hand_over(c, it, made, "Your backpack is full, so you can't take the %s.\n")) {
        return 0;
    }

    if (CreateData(it).personal() && it->driver == IDR_PERSONALCHEST) {
        char buf[300];

        c.log(0, "You feel yourself form a magical connection with the %s.\n", made->reference);
        PersonalData(made).set_owner(c.nr());

        sprintf(buf, "%s Engraved in it are the letters \"%s\".", made->description, c->name);
        if (strlen(buf) < 200) {
            copy_text(made->description, buf);
        }
    }

    if (it->driver == IDR_ATTACKTRIGGER) {
        game().map.notice_hit_me(c, it->x, it->y);
    }

    return 1;
}
