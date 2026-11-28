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
#include "core/funcs.h"
#include "app/game.h"

static int mine_wall(int in, int x, int y)
{
    int temp, carried;

    if (!in) {
        in = world.map[x + y * MAPX].it;
    }
    if (!in) {
        return 0;
    }

    if (world.items[in].data[IDD_MINE_REBUILD]) // add rebuild wall effect
    {
        fx_add_effect(FX_RESPAWNITEM, TICKS * 60 * 15, world.items[in].x, world.items[in].y, world.items[in].temp);
    }

    temp = world.items[in].data[IDD_MINE_NEXT];
    x = world.items[in].x;
    y = world.items[in].y;
    carried = world.items[in].carried;

    world.items[in] = world.item_templates[temp];
    world.items[in].x = x;
    world.items[in].y = y;
    world.items[in].carried = carried;
    world.items[in].temp = temp;
    if (carried) {
        world.items[in].flags |= IF_UPDATE;
    }

    return world.items[in].data[IDD_MINE_STATE];
}

// never called (as in the original)
[[maybe_unused]] static int mine_state(int x, int y)
{
    int in;

    in = world.map[x + y * MAPX].it;
    if (!in) {
        return 0;
    }
    if (world.items[in].driver != IDR_MINEWALL) {
        return 0;
    }

    return world.items[in].data[IDD_MINE_STATE];
}

int MineWallKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int tmp, in2, str;

    str = world.chars[cn].attrib[AT_STREN][5];

    // substract endurance
    if (world.chars[cn].a_end < 1500) {
        Character(cn).log(0, "You're too exhausted to continue digging.\n");
        world.chars[cn].misc_action = DR_IDLE;
        return 0;
    }

    world.chars[cn].a_end -= 1000;

    // check for proper tools!
    if ((in2 = world.chars[cn].worn[WN_RHAND]) != 0) {
        if (world.items[in2].temp == IT_PICKAXE) {
            item_damage_weapon(cn, str / 10);
            str *= 2;
        } else {
            item_damage_weapon(cn, str * 10);
            str /= 4;
        }
        char_play_sound(cn, 11, -150, 0);
        game().map.area_sound(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, 11);
    } else {
        str /= 10;
        if (world.chars[cn].a_hp < 10000) {
            Character(cn).log(
                    0, "You don't want to kill yourself beating at this wall with your bare hands, so you stop.\n");
            world.chars[cn].misc_action = DR_IDLE;
            return 0;
        }
        world.chars[cn].a_hp -= 500;
    }

    tmp = world.items[in].data[IDD_MINE_HP] - str;
    if (tmp <= 0) {
        game().visibility.reset_go(world.items[in].x, world.items[in].y);
        game().map.remove_lights(world.items[in].x, world.items[in].y);

        tmp = mine_wall(in, 0, 0) + 1;

        game().visibility.reset_go(world.items[in].x, world.items[in].y);
        game().map.add_lights(world.items[in].x, world.items[in].y);
    } else {
        world.items[in].data[IDD_MINE_HP] = tmp;
    }

    return 0;
}

int FastMineWallKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();

    if (!cn) {
        return 0;
    }
    if (world.items[in].carried) {
        return 0;
    }

    fx_add_effect(FX_RESPAWNITEM, TICKS * 60 * 15, world.items[in].x, world.items[in].y, world.items[in].temp);

    game().visibility.reset_go(world.items[in].x, world.items[in].y);
    game().map.remove_lights(world.items[in].x, world.items[in].y);

    world.map[world.items[in].x + world.items[in].y * MAPX].it = 0;
    world.items[in].used = USE_EMPTY;

    game().visibility.reset_go(world.items[in].x, world.items[in].y);
    game().map.add_lights(world.items[in].x, world.items[in].y);

    return 1;
}
