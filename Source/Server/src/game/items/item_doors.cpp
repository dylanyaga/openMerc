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

/* the Black Stronghold's star and circle doors open when the four coins in
   front of them show the right part, each turned its own way */
int sub_door_driver(int cn, int in)
{
    Item door(in);
    unsigned int key = door.data(IDD_DOOR_KEY);

    if (key == DOOR_KEY_NEVER) {
        return 0;
    }
    if (key == DOOR_KEY_STAR || key == DOOR_KEY_CIRCLE) // star door in black stronghold
    {
        int empty = 0, star = 0, circle = 0;
        static const int loctab[4] = {344487, 343463, 344488, 343464};

        for (int n = 0; n < 4; n++) {
            Item coin = Tile(loctab[n]).item();
            if (!coin) {
                continue;
            }
            if (coin.data(IDD_COIN_ROTATION) != (unsigned int)n) {
                continue;
            }

            if (coin->temp == IT_BSCOIN_STAR) {
                star++;
            }
            if (coin->temp == IT_BSCOIN_CIRCLE) {
                circle++;
            }
            if (coin->temp == IT_BSCOIN_EMPTY) {
                empty++;
            }
        }

        if (key == DOOR_KEY_STAR && empty == 3 && star == 1) {
            return 1;
        } else if (key == DOOR_KEY_CIRCLE && empty == 3 && circle == 1) {
            return 1;
        } else {
            return 0;
        }
    }

    return 0;
}

/* opens or closes a door (cn 0: the game, e.g. a lever); a locked door
   wants its key in the hand or the backpack, or a lock pick in the hand */
int use_door(int cn, int in)
{
    Character c(cn);
    Item door(in);
    int lock = 0;

    if (Tile::at(door->x, door->y).character()) {
        return 0;
    }

    unsigned int key = door.data(IDD_DOOR_KEY);
    if (key) {
        if (!c) {
            lock = 1;
        } else if (key >= DOOR_KEY_SPECIAL) {
            lock = sub_door_driver(cn, in);
        } else if (Item held = c.held_item(); held && held->temp == key) {
            lock = 1;
            if (door.data(IDD_DOOR_KEYVANISH)) {
                c->citem = 0;
                held->used = USE_EMPTY;
                Character(cn).log(1, "The key vanished.\n");
            }
        } else {
            int n;
            for (n = 0; n < 40; n++) {
                Item carried((int)c->item[n]);
                if (carried && carried->temp == key) {
                    break;
                }
            }
            if (n < 40) {
                lock = 1;
                if (door.data(IDD_DOOR_KEYVANISH)) {
                    Item used_up((int)c->item[n]);
                    c->item[n] = 0;
                    used_up->used = USE_EMPTY;
                    Character(cn).log(1, "The key vanished.\n");
                }
            }
        }
        if (!lock) {
            Item pick = c.held_item();
            if (pick && pick.driver() == IDR_LOCKPICK) // try to pick the lock
            {
                int skill = c->skill[SK_LOCK][5] + pick.data(IDD_LOCKPICK_BONUS);
                int power = door.data(IDD_DOOR_PICKDIFF);
                if (!power || skill < power + RANDOM(20)) {
                    Character(cn).log(0, "You failed to pick the lock.\n");
                } else {
                    lock = 1;
                }
                item_damage_citem(cn, 1);
            }
        }
        if (door.data(IDD_DOOR_LOCKED) && !lock) {
            Character(cn).log(0, "It's locked and you don't have the right key.\n");
            return 0;
        }
    }

    int x = door->x, y = door->y;

    game().visibility.reset_go(x, y);
    game().map.remove_lights(x, y);

    game().map.area_sound(Character(), Character(), x, y, 10);

    if (!door->active) {
        door->flags &= ~(IF_MOVEBLOCK | IF_SIGHTBLOCK);
        door.set_data(IDD_DOOR_LOCKED, 0);
    } else {
        unsigned long long sight = door.tmpl()->flags & IF_SIGHTBLOCK;

        door->flags |= IF_MOVEBLOCK | sight;
        if (lock) {
            door.set_data(IDD_DOOR_LOCKED, 1);
        }
    }
    game().visibility.reset_go(x, y);
    game().map.add_lights(x, y);
    game().map.area_notify(c, Character(), c->x, c->y, NT_SEE, c.nr(), 0, 0, 0);

    return 1;
}

/* switches the door (or other item) on the tile it names */
int use_lever(int cn, int in)
{
    Item target = Tile((int)Item(in).data(IDD_LEVER_TARGET)).item();

    if (!target) {
        return 0;
    }
    if (target->active) {
        return 0;
    }

    use_driver(0, target.nr(), 0);
    target->active = target->duration;
    if (target->light[0] != target->light[1]) {
        game().map.add_light(target->x, target->y, target->light[1] - target->light[0]);
    }

    return 1;
}

/* only the Seyan'du (and the game) open it */
int use_seyan_door(int cn, int in)
{
    Character c(cn);

    if (c && !(c->kindred & KIN_SEYAN_DU)) {
        return 0;
    } else {
        return use_door(cn, in);
    }
}

/* a Black Stronghold coin part turns a quarter */
int use_rotate(int cn, int in)
{
    Item coin(in);

    if (!cn) {
        return 0;
    }

    coin.set_data(IDD_COIN_ROTATION, coin.data(IDD_COIN_ROTATION) + 1);
    if (coin.data(IDD_COIN_ROTATION) > 3) {
        coin.set_data(IDD_COIN_ROTATION, 0);
    }
    coin->sprite[0] = coin.data(IDD_COIN_SPRITE) + coin.data(IDD_COIN_ROTATION);
    coin->flags |= IF_UPDATE;

    return 1;
}

int use_lockpick(int cn, int in)
{
    Character(cn).log(
            0, "You use cannot the lock-pick directly. Hold it under your mouse cursor and click on the door...\n");
    return 0;
}
