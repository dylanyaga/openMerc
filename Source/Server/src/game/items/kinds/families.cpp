/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * UserKind, FloorKind and the item steps they share (game/items/kinds/kinds.h).
 */
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"
#include <array>
#include "game/world/area.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"

/* c takes made, found in it, and is told so (and the log); false if c's
   backpack is full: c is told full (its %s: made's reference) and made is gone */
bool hand_over(Character c, Item it, Item made, const char *full)
{
    if (!c.take(made)) {
        c.log(0, "%s", filled(full, {made->reference}).c_str());
        made->used = USE_EMPTY;
        return false;
    }
    c.log(1, "You got a %s.\n", made->reference);
    chlog(c.nr(), "Got %s from %s", made->name, it->name);
    return true;
}

bool is_nolab_item(Item it)
{
    if (!it.sane()) {
        return false;
    }

    switch (it->temp) {
    case IT_TAVERNSCROLL:   // tavern scroll
    case IT_LAGSCROLL:      // lag scroll
    case IT_GORNSCROLL:     // gorn scroll
    case IT_FORESTSCROLL:   // forest scroll
    case IT_STAFFERSSCROLL: // staffers corner scroll
    case IT_INNSCROLL:      // inn scroll
    case IT_ARENASCROLL:    // arena scroll
        return true;
    default:
        return false;
    }
}

int UserKind::use(Character c, Item it) const
{
    if (!c) {
        return p_.nobody;
    }
    return p_.use_by(c, it);
}

void UserKind::expire(Item it) const
{
    p_.expire ? p_.expire(it) : ItemKind::expire(it);
}

void UserKind::look(Character c, Item it) const
{
    p_.look ? p_.look(c, it) : ItemKind::look(c, it);
}

void UserKind::describe_more(Character viewer, Item it) const
{
    if (p_.describe_more) {
        p_.describe_more(viewer, it);
    }
}

int FloorKind::use(Character, Item) const
{
    return 0;
}

int FloorKind::step(Character c, Item it) const
{
    return p_.step(c, it);
}

void FloorKind::step_off(Character c, Item it) const
{
    if (p_.step_off) {
        p_.step_off(c, it);
    }
}
