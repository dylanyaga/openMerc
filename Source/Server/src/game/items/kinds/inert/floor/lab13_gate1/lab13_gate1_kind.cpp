/*
 * Lab13Gate1Kind (game/items/kinds/inert/floor/lab13_gate1/lab13_gate1_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/inert/floor/lab13_gate1/lab13_gate1_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"

int Lab13Gate1Kind::step(Character c, Item it) const
{
    int flag = 0;
    int n;

    if (!(c->kindred & KIN_HARAKIM) && !(c->kindred & KIN_TEMPLAR) && !(c->kindred & KIN_MERCENARY) &&
        !(c->kindred & KIN_SORCERER) && !(c->kindred & KIN_WARRIOR)) {
        c.log(0, "This portal opens only for Harakim, Templars, Mercenaries, Warrior and Sorcerers.\n");
        return -1;
    }

    if (!c.hand().empty()) {
        flag = 1;
    }

    for (n = 0; n < 40 && !flag; n++) {
        if (c->item[n]) {
            flag = 1;
        }
    }

    for (n = 0; n < 20 && !flag; n++) {
        if (c->worn[n]) {
            flag = 1;
        }
    }

    if (flag) {
        c.log(0, "You may not pass unless you leave all your items behind.\n");
        return -1;
    }

    for (n = 0; n < MAXSPELL; n++) {
        if (Item sp = Item((int)c->spell[n])) {
            sp->used = USE_EMPTY;
            c->spell[n] = 0;
        }
    }
    c.update();

    return 1;
}
