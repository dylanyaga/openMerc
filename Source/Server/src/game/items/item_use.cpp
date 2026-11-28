/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* use_driver(): using an item (the special use handlers are in item_behaviour.cpp's table and the item_*.cpp files). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "game/items/item_behaviour.h"
#include "core/funcs.h"
#include "app/game.h"

void use_driver(int cn, int in, int carried)
{
    int ret, m;

    if (in <= 0 || in >= MAXITEM) {
        return;
    }
    if (cn < 0 || cn >= MAXCHARS) {
        return;
    }
    if (cn && (world.chars[cn].flags & CF_BUILDMODE)) {
        return;
    }

    if (cn && !carried) {
        world.chars[cn].cerrno = ERR_FAILED; // will be overriden later if another result is desired
    }
    if ((world.items[in].flags & IF_USE) || !cn) {
        // check prerequisites (cost, minium stats etc) !!!
        // remove cost !!!

        if (!carried) {
            m = world.items[in].x + world.items[in].y * MAPX;
            if (world.map[m].ch || world.map[m].to_ch) {
                return;
            }
        }

        if (world.items[in].flags & IF_USESPECIAL) {
            const ItemBehaviour &behaviour = item_behaviour(world.items[in].driver);

            if (behaviour.use) {
                ret = behaviour.use(cn, in);
            } else {
                xlog("use_driver (use_driver.c): Unknown use_driver %d for item %d", world.items[in].driver, in);
                ret = 0;
            }
            if (cn) {
                if (!ret) {
                    if (!carried) {
                        world.chars[cn].cerrno = ERR_FAILED;
                    }
                    return;
                } else if (!carried) {
                    world.chars[cn].cerrno = ERR_SUCCESS;
                }
            }
            Character(cn).update();
        }
        if (!cn) {
            return; // item_tick does activate and deactive as well
        }
        if (world.items[in].active) {
            if (world.items[in].flags & IF_USEDEACTIVATE) {
                world.items[in].active = 0;
                if (world.items[in].light[0] != world.items[in].light[1] && world.items[in].x > 0) {
                    game().map.add_light(world.items[in].x, world.items[in].y,
                                         world.items[in].light[0] - world.items[in].light[1]);
                }
                if (carried) {
                    world.items[in].flags |= IF_UPDATE;
                    Character(cn).update();
                }
                if (cn && !carried) {
                    world.chars[cn].cerrno = ERR_SUCCESS;
                }
            }
        } else {
            if (world.items[in].flags & IF_USEACTIVATE) {
                world.items[in].active = world.items[in].duration;
                if (world.items[in].light[0] != world.items[in].light[1] && world.items[in].x > 0) {
                    game().map.add_light(world.items[in].x, world.items[in].y,
                                         world.items[in].light[1] - world.items[in].light[0]);
                }
                if (carried) {
                    world.items[in].flags |= IF_UPDATE;
                    Character(cn).update();
                }
                if (cn && !carried) {
                    world.chars[cn].cerrno = ERR_SUCCESS;
                }
            }
            if (carried && (world.items[in].flags & IF_USEDESTROY)) {
                if (world.items[in].min_rank > Character(cn).rank()) {
                    Character(cn).log(0, "You're not experienced enough to use this.\n");
                    return;
                }

                chlog(cn, "Used %s", world.items[in].name);

                world.chars[cn].a_hp += world.items[in].hp[0] * 1000;
                if (world.chars[cn].a_hp < 0) {
                    world.chars[cn].a_hp = 0;
                }
                world.chars[cn].a_end += world.items[in].end[0] * 1000;
                if (world.chars[cn].a_end < 0) {
                    world.chars[cn].a_end = 0;
                }
                world.chars[cn].a_mana += world.items[in].mana[0] * 1000;
                if (world.chars[cn].a_mana < 0) {
                    world.chars[cn].a_mana = 0;
                }

                if (world.items[in].duration) {
                    spell_from_item(cn, in);
                }

                world.items[in].used = USE_EMPTY;
                Character(cn).release(Item(in));

                if (world.chars[cn].a_hp < 500) {
                    game().map.area_log(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, 0,
                                        "%s was killed by %s.\n", world.chars[cn].name, world.items[in].reference);

                    Character(cn).log(0, "You were killed by %s.\n", world.items[in].reference);

                    Character(cn).die(Character());
                }

                Character(cn).update();
            }
        }
    }
}
