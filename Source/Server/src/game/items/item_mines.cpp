/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Mining walls. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "app/game.h"
#include "game/effect_kind.h"
#include "game/tick.h"

static int mine_wall(int in, int x, int y)
{
    int temp, carried;

    if (!in) {
        in = Tile::at(x, y)->it;
    }
    if (!in) {
        return 0;
    }
    Item wall(in);

    if (wall.data(IDD_MINE_REBUILD)) // add rebuild wall effect
    {
        fx_add_effect(FX_RESPAWNITEM, TICKS * 60 * 15, wall->x, wall->y, wall->temp);
    }

    temp = wall.data(IDD_MINE_NEXT);
    x = wall->x;
    y = wall->y;
    carried = wall->carried;

    wall.rec() = ItemTemplate(temp).rec();
    wall->x = x;
    wall->y = y;
    wall->carried = carried;
    wall->temp = temp;
    if (carried) {
        wall->flags |= IF_UPDATE;
    }

    return wall.data(IDD_MINE_STATE);
}

// never called (as in the original)
[[maybe_unused]] static int mine_state(int x, int y)
{
    int in;

    in = Tile::at(x, y)->it;
    if (!in) {
        return 0;
    }
    Item wall(in);
    if (wall->driver != IDR_MINEWALL) {
        return 0;
    }

    return wall.data(IDD_MINE_STATE);
}

int MineWallKind::use(Character c, Item it) const
{
    int tmp, in2, str;

    str = c->attrib[AT_STREN][5];

    // substract endurance
    if (c->a_end < 1500) {
        c.log(0, "You're too exhausted to continue digging.\n");
        c->misc_action = DR_IDLE;
        return 0;
    }

    c->a_end -= 1000;

    // check for proper tools!
    if ((in2 = c->worn[WN_RHAND]) != 0) {
        if (Item(in2)->temp == IT_PICKAXE) {
            item_damage_weapon(c.nr(), str / 10);
            str *= 2;
        } else {
            item_damage_weapon(c.nr(), str * 10);
            str /= 4;
        }
        char_play_sound(c.nr(), 11, -150, 0);
        game().map.area_sound(c, Character(), c->x, c->y, 11);
    } else {
        str /= 10;
        if (c->a_hp < 10000) {
            c.log(0, "You don't want to kill yourself beating at this wall with your bare hands, so you stop.\n");
            c->misc_action = DR_IDLE;
            return 0;
        }
        c->a_hp -= 500;
    }

    tmp = it.data(IDD_MINE_HP) - str;
    if (tmp <= 0) {
        game().visibility.reset_go(it->x, it->y);
        game().map.remove_lights(it->x, it->y);

        tmp = mine_wall(it.nr(), 0, 0) + 1;

        game().visibility.reset_go(it->x, it->y);
        game().map.add_lights(it->x, it->y);
    } else {
        it.set_data(IDD_MINE_HP, tmp);
    }

    return 0;
}

int FastMineWallKind::use(Character c, Item it) const
{
    if (!c) {
        return 0;
    }
    if (it->carried) {
        return 0;
    }

    fx_add_effect(FX_RESPAWNITEM, TICKS * 60 * 15, it->x, it->y, it->temp);

    game().visibility.reset_go(it->x, it->y);
    game().map.remove_lights(it->x, it->y);

    Tile::at(it->x, it->y)->it = 0;
    it->used = USE_EMPTY;

    game().visibility.reset_go(it->x, it->y);
    game().map.add_lights(it->x, it->y);

    return 1;
}
