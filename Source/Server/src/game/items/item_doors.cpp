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
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "app/game.h"

/* the Black Stronghold's star and circle doors open when the four coins in
   front of them show the right part, each turned its own way */
int sub_door_driver(Item door)
{
    unsigned int key = DoorData(door).key();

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
            if (CoinData(coin).rotation() != (unsigned int)n) {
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

/* opens or closes a door (c no one: the game, e.g. a lever); a locked door
   wants its key in the hand or the backpack, or a lock pick in the hand */
int DoorKind::use(Character c, Item door) const
{
    int lock = 0;

    if (Tile::at(door->x, door->y).character()) {
        return 0;
    }

    unsigned int key = DoorData(door).key();
    if (key) {
        if (!c) {
            lock = 1;
        } else if (key >= DOOR_KEY_SPECIAL) {
            lock = sub_door_driver(door);
        } else if (Item held = c.held_item(); held && held->temp == key) {
            lock = 1;
            if (DoorData(door).keyvanish()) {
                c->citem = 0;
                held->used = USE_EMPTY;
                c.log(1, "The key vanished.\n");
            }
        } else {
            int n;
            for (n = 0; n < MAXINV; n++) {
                Item carried((int)c->item[n]);
                if (carried && carried->temp == key) {
                    break;
                }
            }
            if (n < MAXINV) {
                lock = 1;
                if (DoorData(door).keyvanish()) {
                    Item used_up((int)c->item[n]);
                    c->item[n] = 0;
                    used_up->used = USE_EMPTY;
                    c.log(1, "The key vanished.\n");
                }
            }
        }
        if (!lock) {
            Item pick = c.held_item();
            if (pick && pick.driver() == IDR_LOCKPICK) // try to pick the lock
            {
                int skill = c->skill[SK_LOCK][ST_TOTAL] + LockpickData(pick).bonus();
                int power = DoorData(door).pickdiff();
                if (!power || skill < power + RANDOM(20)) {
                    c.log(0, "You failed to pick the lock.\n");
                } else {
                    lock = 1;
                }
                c.damage_held(1);
            }
        }
        if (DoorData(door).locked() && !lock) {
            c.log(0, "It's locked and you don't have the right key.\n");
            return 0;
        }
    }

    int x = door->x, y = door->y;

    game().visibility.reset_go(x, y);
    game().map.remove_lights(x, y);

    game().map.area_sound(Character(), Character(), x, y, 10);

    if (!door->active) {
        door->flags &= ~(IF_MOVEBLOCK | IF_SIGHTBLOCK);
        DoorData(door).set_locked(0);
    } else {
        unsigned long long sight = door.tmpl()->flags & IF_SIGHTBLOCK;

        door->flags |= IF_MOVEBLOCK | sight;
        if (lock) {
            DoorData(door).set_locked(1);
        }
    }
    game().visibility.reset_go(x, y);
    game().map.add_lights(x, y);
    game().map.notice_see(c);

    return 1;
}

/* switches the door (or other item) on the tile it names */
int LeverKind::use(Character c, Item lever) const
{
    Item target = Tile((int)LeverData(lever).target()).item();

    if (!target) {
        return 0;
    }
    if (target->active) {
        return 0;
    }

    target.use(Character(), false);
    target->active = target->duration;
    if (target->light[0] != target->light[1]) {
        game().map.add_light(target->x, target->y, target->light[1] - target->light[0]);
    }

    return 1;
}

/* only the Seyan'du (and the game) open it */
int SeyanDoorKind::use(Character c, Item door) const
{
    if (c && !(c->kindred & KIN_SEYAN_DU)) {
        return 0;
    } else {
        return DoorKind::use(c, door);
    }
}

/* a Black Stronghold coin part turns a quarter */
int CoinKind::use(Character c, Item coin) const
{
    if (!c) {
        return 0;
    }

    CoinData(coin).set_rotation(CoinData(coin).rotation() + 1);
    if (CoinData(coin).rotation() > 3) {
        CoinData(coin).set_rotation(0);
    }
    coin->sprite[0] = CoinData(coin).sprite() + CoinData(coin).rotation();
    coin->flags |= IF_UPDATE;

    return 1;
}

int LockpickKind::use(Character c, Item it) const
{
    c.log(0, "You use cannot the lock-pick directly. Hold it under your mouse cursor and click on the door...\n");
    return 0;
}
