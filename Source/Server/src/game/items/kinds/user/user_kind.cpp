/*
 * UserKind (game/items/kinds/user/user_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/user_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"
#include <array>
#include "game/area.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"

/* c takes made, found in it, and is told so (and the log); false if c's
   backpack is full: c is told full (its %s: made's reference) and made is gone */
bool UserKind::hand_over(Character c, Item it, Item made, const char *full)
{
    if (!c.take(made)) {
        c.log(0, full, made->reference);
        made->used = USE_EMPTY;
        return false;
    }
    c.log(1, "You got a %s.\n", made->reference);
    chlog(c.nr(), "Got %s from %s", made->name, it->name);
    return true;
}

int UserKind::is_nolab_item(int in)
{
    if (!Item(in).sane()) {
        return 0;
    }

    switch (Item(in)->temp) {
    case IT_TAVERNSCROLL:   // tavern scroll
    case IT_LAGSCROLL:      // lag scroll
    case IT_GORNSCROLL:     // gorn scroll
    case IT_FORESTSCROLL:   // forest scroll
    case IT_STAFFERSSCROLL: // staffers corner scroll
    case IT_INNSCROLL:      // inn scroll
    case IT_ARENASCROLL:    // arena scroll
        return 1;
    default:
        return 0;
    }
}

int UserKind::use(Character c, Item it) const
{
    if (!c) {
        return nobody(it);
    }
    return use_by(c, it);
}

int UserKind::nobody(Item it) const
{
    return 0;
}
