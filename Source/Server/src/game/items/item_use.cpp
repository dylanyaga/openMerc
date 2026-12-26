/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Item::use(): using an item (what a driver's IF_USESPECIAL items do is its ItemKind: item_kind.h). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/npc/driver.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"
#include "game/quests/quest_items.h"
#include "game/quests/quest_rules.h"

namespace {

/* he drinks, eats or reads it up, if his rank is high enough: what it gives or takes at once, its spell, or his death */
void consume(Character c, Item it)
{
    if (it->min_rank > c.rank()) {
        c.log(0, "You're not experienced enough to use this.\n");
        return;
    }
    chlog(c.nr(), "Used %s", it->name);

    for (const Pool &pool : POOLS) {
        c.rec().*pool.left = max(0, c.rec().*pool.left + to_milli((it.rec().*pool.of_item)[IB_WORN]));
    }
    if (it->duration) {
        c.spell_from_item(it);
    }
    c.use_up(it);

    if (c->a_hp < 500) {
        game().map.area_log(c, Character(), c->x, c->y, 0, "%s was killed by %s.\n", c->name, it->reference);
        c.log(0, "You were killed by %s.\n", it->reference);
        c.die(Character());
    }
    c.update();
}

} // namespace

void Item::use(Character c, bool carried) const
{
    const Item it = *this;
    /* what the one who went to use a thing on the ground hears of it (cerrno); a carried one has no such result */
    const auto result = [&](bool success) {
        if (c && !carried) {
            c->cerrno = success ? ERR_SUCCESS : ERR_FAILED;
        }
    };
    const auto switched = [&](unsigned int ticks) {
        it.switch_to(ticks);
        if (carried) {
            it->flags |= IF_UPDATE;
            c.update();
        }
        result(true);
    };

    if (!it.sane() || (c && !c.sane())) {
        return;
    }
    result(false);
    if (c && !it.has(IF_USE)) {
        return;
    }
    if (!carried) {
        const Tile tile = Tile::at(it->x, it->y);
        if (tile.character() || tile.to_character()) {
            return;
        }
    }

    bool found = false; /* something for a quest */
    if (c && !carried) {
        found = quest_search(c, it);
        found |= quest_use(c, it);
        result(found);
    }

    if (it.has(IF_USESPECIAL)) {
        const bool done = item_kind(it->driver).use(c, it) != 0;

        result(done || found);
        if (c && !done) {
            return;
        }
        c.update();
    }
    if (!c) {
        return; /* the game itself (ItemTicker) switches it on and off */
    }

    if (it->active) {
        if (it.has(IF_USEDEACTIVATE)) {
            switched(0);
        }
        return;
    }
    if (it.has(IF_USEACTIVATE)) {
        switched(it->duration);
    }
    if (carried && it.has(IF_USEDESTROY)) {
        consume(c, it);
    }
}
