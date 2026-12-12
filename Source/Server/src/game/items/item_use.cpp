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

void Item::use(Character c, bool carried) const
{
    Item it = *this;

    if (it.nr() <= 0 || it.nr() >= MAXITEM) {
        return;
    }
    if (c.nr() < 0 || c.nr() >= MAXCHARS) {
        return;
    }
    if (c && c.has(CF_BUILDMODE)) {
        return;
    }

    if (c && !carried) {
        c->cerrno = ERR_FAILED; // will be overriden later if another result is desired
    }
    if (it.has(IF_USE) || !c) {
        // check prerequisites (cost, minium stats etc) !!!
        // remove cost !!!

        if (!carried) {
            Tile tile = Tile::at(it->x, it->y);
            if (tile.character() || tile.to_character()) {
                return;
            }
        }

        if (it.has(IF_USESPECIAL)) {
            int ret = item_kind(it->driver).use(c, it);
            if (c) {
                if (!ret) {
                    if (!carried) {
                        c->cerrno = ERR_FAILED;
                    }
                    return;
                } else if (!carried) {
                    c->cerrno = ERR_SUCCESS;
                }
            }
            c.update();
        }
        if (!c) {
            return; // item_tick does activate and deactive as well
        }
        if (it->active) {
            if (it.has(IF_USEDEACTIVATE)) {
                it->active = 0;
                if (it->light[0] != it->light[1] && it->x > 0) {
                    game().map.add_light(it->x, it->y, it->light[0] - it->light[1]);
                }
                if (carried) {
                    it->flags |= IF_UPDATE;
                    c.update();
                }
                if (c && !carried) {
                    c->cerrno = ERR_SUCCESS;
                }
            }
        } else {
            if (it.has(IF_USEACTIVATE)) {
                it->active = it->duration;
                if (it->light[0] != it->light[1] && it->x > 0) {
                    game().map.add_light(it->x, it->y, it->light[1] - it->light[0]);
                }
                if (carried) {
                    it->flags |= IF_UPDATE;
                    c.update();
                }
                if (c && !carried) {
                    c->cerrno = ERR_SUCCESS;
                }
            }
            if (carried && it.has(IF_USEDESTROY)) {
                if (it->min_rank > c.rank()) {
                    c.log(0, "You're not experienced enough to use this.\n");
                    return;
                }

                chlog(c.nr(), "Used %s", it->name);

                c->a_hp += to_milli(it->hp[IB_WORN]);
                if (c->a_hp < 0) {
                    c->a_hp = 0;
                }
                c->a_end += to_milli(it->end[IB_WORN]);
                if (c->a_end < 0) {
                    c->a_end = 0;
                }
                c->a_mana += to_milli(it->mana[IB_WORN]);
                if (c->a_mana < 0) {
                    c->a_mana = 0;
                }

                if (it->duration) {
                    c.spell_from_item(it);
                }

                it->used = USE_EMPTY;
                c.release(it);

                if (c->a_hp < 500) {
                    game().map.area_log(c, Character(), c->x, c->y, 0, "%s was killed by %s.\n", c->name,
                                        it->reference);

                    c.log(0, "You were killed by %s.\n", it->reference);

                    c.die(Character());
                }

                c.update();
            }
        }
    }
}
