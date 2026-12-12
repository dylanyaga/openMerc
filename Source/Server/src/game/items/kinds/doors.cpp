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
 * Item kinds (game/items/kinds/item_kind.h): doors, levers, lock picks, switches and
 * the coin parts.
 */
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include <ctype.h>
#include "core/helper.h"
#include "core/entity.h"
#include "app/game_log.h"

namespace {

/* doors, also invisible ones; the Seyan'du's only open for the Seyan'du (and the world) */
class DoorKind final : public ItemKind {
  public:
    constexpr explicit DoorKind(bool seyan_only) : seyan_only_(seyan_only)
    {}
    int use(Character c, Item it) const override;

  private:
    bool seyan_only_;
};

} // namespace

/* opens or closes a door (c no one: the game, e.g. a lever); a locked door
   wants its key in the hand or the backpack, or a lock pick in the hand */
int DoorKind::use(Character c, Item door) const
{
    if (seyan_only_ && c && !(c->kindred & KIN_SEYAN_DU)) {
        return 0;
    }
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

namespace {

/* levers (and a picture) (item_doors.cpp) */
class LeverKind final : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

} // namespace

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

namespace {

/* lab 9 one-way doors (lab9.cpp) */
class Lab9DoorKind final : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

} // namespace

/* one way door in lab 9. mostly copied from use_door() */
/* data[3] = switch bank number (1..5) */
int Lab9DoorKind::use(Character c, Item it) const
{
    int temp, flags;

    if (Tile::at(it->x, it->y)->ch) {
        return 0;
    }

    // This statement allows free movement southward.
    if (!c) {
        it->active = 1; // just so it will close for sure
    } else if (!it->active && ((c->x > it->x) || (c->y < it->y))) {
        c.log(0, "It's locked and no key will open it.\n");
        return 0;
    }
    game().visibility.reset_go(it->x, it->y);
    game().map.remove_lights(it->x, it->y);

    game().map.area_sound(Character(), Character(), it->x, it->y, 10);

    if (!it->active) // open door
    {
        it->flags &= ~(IF_MOVEBLOCK | IF_SIGHTBLOCK);
        Lab9DoorData(it).set_closed(0);
    } else // close door
    {
        temp = it->temp;
        flags = ItemTemplate(temp)->flags & IF_SIGHTBLOCK;
        it->flags |= IF_MOVEBLOCK | flags;
        Lab9DoorData(it).set_closed(1);
        game().riddles.reset_bank(Lab9DoorData(it).bank(), false);
    }
    game().visibility.reset_go(it->x, it->y);
    game().map.add_lights(it->x, it->y);
    game().map.notice_see(c);

    return 1;
}

namespace {

/* lab 9 switches (lab9.cpp) */
class Lab9SwitchKind final : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

} // namespace

/* flip a switch in Lab 9 */
int Lab9SwitchKind::use(Character c, Item it) const
{
    chlog(c.nr(), "flipped a switch.");
    Lab9SwitchData(it).set_state(!Lab9SwitchData(it).state());
    game().map.area_sound(Character(), Character(), it->x, it->y, 10);
    if (game().riddles.check_door(Lab9SwitchData(it).bank())) {
        c.log(2, "You hear a door open nearby.\n");
    }
    return 1;
}

static int lockpick_use(Character c, Item it)
{
    c.log(0, "You use cannot the lock-pick directly. Hold it under your mouse cursor and click on the door...\n");
    return 0;
}

/* a Black Stronghold coin part turns a quarter */
static int coin_use(Character c, Item coin)
{
    CoinData(coin).set_rotation(CoinData(coin).rotation() + 1);
    if (CoinData(coin).rotation() > 3) {
        CoinData(coin).set_rotation(0);
    }
    coin->sprite[0] = CoinData(coin).sprite() + CoinData(coin).rotation();
    coin->flags |= IF_UPDATE;

    return 1;
}

namespace {

const DoorKind door{false};
const DoorKind seyan_door{true};
const LeverKind lever{};
const Lab9DoorKind lab9_door{};
const Lab9SwitchKind lab9_switch{};
/* lock pick (used on a door) (item_doors.cpp) */
const UserKind lockpick{{.use_by = lockpick_use}};
/* Black Stronghold coin parts (rotate) (item_doors.cpp) */
const UserKind coin{{.use_by = coin_use}};
} // namespace

const ItemKind &door_kind = door;
const ItemKind &seyan_door_kind = seyan_door;
const ItemKind &lever_kind = lever;
const ItemKind &lab9_door_kind = lab9_door;
const ItemKind &lab9_switch_kind = lab9_switch;
const ItemKind &lockpick_kind = lockpick;
const ItemKind &coin_kind = coin;
