/*
 * DoorKind (game/items/kinds/door/door_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/door/door_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"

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
        } else if (Item held = c.hand().item(); held && held->temp == key) {
            lock = 1;
            if (DoorData(door).keyvanish()) {
                c.hand().clear();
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
            Item pick = c.hand().item();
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
