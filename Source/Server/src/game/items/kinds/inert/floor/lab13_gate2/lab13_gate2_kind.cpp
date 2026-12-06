/*
 * Lab13Gate2Kind (game/items/kinds/inert/floor/lab13_gate2/lab13_gate2_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/inert/floor/lab13_gate2/lab13_gate2_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"

int Lab13Gate2Kind::step(Character c, Item it) const
{
    int x, y, co, n, flag = 0, in2;

    if (!Character(c.nr()).is_player()) {
        return -1;
    }

    for (x = 48; x <= 80 && !flag; x++) {
        for (y = 594; y <= 608 && !flag; y++) {
            if ((co = Tile::at(x, y)->ch) != 0 && co != c.nr() && Character(co).is_player()) {
                flag = 1;
            }
            if ((in2 = Tile::at(x, y)->it) != 0 &&
                (Item(in2)->temp == IT_GORGE13KEY || Item(in2)->temp == IT_TOMBSTONE)) {
                flag = 2;
            }
        }
    }

    for (x = 38; x <= 48 && !flag; x++) {
        for (y = 593; y <= 602 && !flag; y++) {
            if ((co = Tile::at(x, y)->ch) != 0 && co != c.nr() && Character(co).is_player()) {
                flag = 1;
            }
            if ((in2 = Tile::at(x, y)->it) != 0 &&
                (Item(in2)->temp == IT_GORGE13KEY || Item(in2)->temp == IT_TOMBSTONE)) {
                flag = 2;
            }
        }
    }

    if (flag == 2) {
        c.log(0, "The Final Test is waiting for a certain item to expire, please try again later.\n");
        return -1;
    }

    if (flag) {
        c.log(0, "You may not pass while another player is inside.\n");
        return -1;
    }

    for (n = flag = 0; n < MAXCHARS; n++) {
        if (Character(n)->used != USE_ACTIVE || Character(n).is_body()) {
            continue;
        }
        if (Character(n)->temp != CT_GATEKEEPER) {
            continue;
        }
        if (Character(n)->a_hp > Character(n)->hp[ST_TOTAL] * 900 &&
            Character(n)->a_mana > Character(n)->mana[ST_TOTAL] * 900) {
            flag = 1;
        }
        break;
    }
    if (!flag) {
        c.log(0, "The Gatekeeper is currently busy. Please try again in a few minutes.\n");
        return -1;
    }

    if (!DoorData(Item(IN_LAB13DOOR)).locked()) {
        c.log(0, "The doors aren't closed again yet. Please try again in a few minutes.\n");
        return -1;
    }

    for (n = 0; n < MAXSPELL; n++) {
        if (Item sp = Item((int)c->spell[n])) {
            sp->used = USE_EMPTY;
            c->spell[n] = 0;
        }
    }

    for (auto [slot, item] : c.inventory()) {
        if (item->temp == IT_GORGE13KEY) {
            c->item[slot] = 0;
            item->used = USE_EMPTY;
        }
    }
    if ((in2 = c->citem) != 0 && !(in2 & 0x80000000) && Item(in2)->temp == IT_GORGE13KEY) {
        c->citem = 0;
        Item(in2)->used = USE_EMPTY;
    }
    c.update();

    return 1;
}
