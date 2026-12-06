/*
 * TombKind (game/items/kinds/user/tomb/tomb_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/tomb/tomb_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"

int TombKind::use_by(Character c, Item it) const
{
    Character body(TombData(it).body());
    int owner = body.data(CHD_CORPSEOWNER);

    // prevent graverobbing by the unauthorized
    if (owner && owner != c.nr() && !c.may_attack(Character(owner), 0) && Character(owner).data(CHD_ALLOW) != c.nr()) {
        c.log(0,
              "This is %s's grave, not yours. "
              "You may only search it with %s permission.\n",
              Character(owner)->name, Character(owner).his_her());
        if (body.active() && Character(owner)->x) {
            Character(owner).log(0,
                                 "%s just tried to search your grave. "
                                 "You must #ALLOW %s if you want %s to.\n",
                                 c->name, c->name, Character(c.nr()).him_her());
        }
        return 0;
    }

    c.log(1, "You search the remains of %s.\n", body->reference);
    c.look_at(body, 0, 0, 1);
    return 1;
}
