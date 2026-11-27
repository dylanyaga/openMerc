/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Doors, levers, locks and the rotating coins. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "core/funcs.h"
#include "app/game.h"

int sub_door_driver(int cn, int in)
{
    if (world.items[in].data[IDD_DOOR_KEY] == 65500) {
        return 0;
    }
    if (world.items[in].data[IDD_DOOR_KEY] == 65501 ||
        world.items[in].data[IDD_DOOR_KEY] == 65502) // star door in black stronghold
    {
        int empty = 0, star = 0, circle = 0, in2, n;
        static int loctab[4] = {344487, 343463, 344488, 343464};

        for (n = 0; n < 4; n++) {
            in2 = world.map[loctab[n]].it;
            if (!in2) {
                continue;
            }
            if (world.items[in2].data[IDD_COIN_ROTATION] != (unsigned int)n) {
                continue;
            }

            if (world.items[in2].temp == IT_BSCOIN_STAR) {
                star++;
            }
            if (world.items[in2].temp == IT_BSCOIN_CIRCLE) {
                circle++;
            }
            if (world.items[in2].temp == IT_BSCOIN_EMPTY) {
                empty++;
            }
        }

        if (world.items[in].data[IDD_DOOR_KEY] == 65501 && empty == 3 && star == 1) {
            return 1;
        } else if (world.items[in].data[IDD_DOOR_KEY] == 65502 && empty == 3 && circle == 1) {
            return 1;
        } else {
            return 0;
        }
    }

    return 0;
}

int use_door(int cn, int in)
{
    int in2, lock = 0, n, skill, power, temp, flags;

    if (world.map[world.items[in].x + world.items[in].y * MAPX].ch) {
        return 0;
    }

    if (world.items[in].data[IDD_DOOR_KEY]) {
        if (cn == 0) {
            lock = 1;
        } else if (world.items[in].data[IDD_DOOR_KEY] >= 65500) {
            lock = sub_door_driver(cn, in);
        } else if ((in2 = world.chars[cn].citem) != 0 && !(in2 & 0x80000000) &&
                   world.items[in2].temp == world.items[in].data[IDD_DOOR_KEY]) {
            lock = 1;
            if (world.items[in].data[IDD_DOOR_KEYVANISH]) {
                world.chars[cn].citem = 0;
                world.items[in2].used = USE_EMPTY;
                do_char_log(cn, 1, "The key vanished.\n");
            }
        } else {
            for (n = 0; n < 40; n++) {
                if ((in2 = world.chars[cn].item[n]) != 0) {
                    if (world.items[in2].temp == world.items[in].data[IDD_DOOR_KEY]) {
                        break;
                    }
                }
            }
            if (n < 40) {
                lock = 1;
                if (world.items[in].data[IDD_DOOR_KEYVANISH]) {
                    world.chars[cn].item[n] = 0;
                    world.items[in2].used = USE_EMPTY;
                    do_char_log(cn, 1, "The key vanished.\n");
                }
            }
        }
        if (!lock && (in2 = world.chars[cn].citem) != 0 && !(in2 & 0x80000000) &&
            world.items[in2].driver == IDR_LOCKPICK) // try to pick the lock
        {
            skill = world.chars[cn].skill[SK_LOCK][5] + world.items[in2].data[IDD_LOCKPICK_BONUS];
            power = world.items[in].data[IDD_DOOR_PICKDIFF];
            if (!power || skill < power + RANDOM(20)) {
                do_char_log(cn, 0, "You failed to pick the lock.\n");
            } else {
                lock = 1;
            }
            item_damage_citem(cn, 1);
        }
        if (world.items[in].data[IDD_DOOR_LOCKED] && !lock) {
            do_char_log(cn, 0, "It's locked and you don't have the right key.\n");
            return 0;
        }
    }
    game().visibility.reset_go(world.items[in].x, world.items[in].y);
    remove_lights(world.items[in].x, world.items[in].y);

    do_area_sound(0, 0, world.items[in].x, world.items[in].y, 10);

    if (!world.items[in].active) {
        world.items[in].flags &= ~(IF_MOVEBLOCK | IF_SIGHTBLOCK);
        world.items[in].data[IDD_DOOR_LOCKED] = 0;
    } else {
        temp = world.items[in].temp;
        flags = world.item_templates[temp].flags & IF_SIGHTBLOCK;

        world.items[in].flags |= IF_MOVEBLOCK | flags;
        if (lock) {
            world.items[in].data[IDD_DOOR_LOCKED] = 1;
        }
    }
    game().visibility.reset_go(world.items[in].x, world.items[in].y);
    add_lights(world.items[in].x, world.items[in].y);
    do_area_notify(cn, 0, world.chars[cn].x, world.chars[cn].y, NT_SEE, cn, 0, 0, 0);

    return 1;
}

int use_lever(int cn, int in)
{
    int in2, m;

    m = world.items[in].data[IDD_LEVER_TARGET];
    in2 = world.map[m].it;

    if (!in2) {
        return 0;
    }
    if (world.items[in2].active) {
        return 0;
    }

    use_driver(0, in2, 0);
    world.items[in2].active = world.items[in2].duration;
    if (world.items[in2].light[0] != world.items[in2].light[1]) {
        do_add_light(world.items[in2].x, world.items[in2].y, world.items[in2].light[1] - world.items[in2].light[0]);
    }

    return 1;
}

int use_seyan_door(int cn, int in)
{
    if (cn && !(world.chars[cn].kindred & KIN_SEYAN_DU)) {
        return 0;
    } else {
        return use_door(cn, in);
    }
}

int use_rotate(int cn, int in)
{
    if (!cn) {
        return 0;
    }

    world.items[in].data[IDD_COIN_ROTATION]++;
    if (world.items[in].data[IDD_COIN_ROTATION] > 3) {
        world.items[in].data[IDD_COIN_ROTATION] = 0;
    }
    world.items[in].sprite[0] = world.items[in].data[IDD_COIN_SPRITE] + world.items[in].data[IDD_COIN_ROTATION];
    world.items[in].flags |= IF_UPDATE;

    return 1;
}

int use_lockpick(int cn, int in)
{
    do_char_log(cn, 0,
                "You use cannot the lock-pick directly. Hold it under your mouse cursor and click on the door...\n");
    return 0;
}
