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
 * Item kinds (game/items/kinds/item_kind.h): the walls of the mines.
 */
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "game/effects/effect_kind.h"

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

    if (MineWallData(wall).rebuild()) // add rebuild wall effect
    {
        fx_add_effect(FX_RESPAWNITEM, minutes(15), wall->x, wall->y, wall->temp);
    }

    temp = MineWallData(wall).next();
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

    return MineWallData(wall).state();
}

static int mine_wall_use(Character c, Item it)
{
    int tmp, in2, str;

    str = c->attrib[AT_STREN][ST_TOTAL];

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
            c.damage_weapon(str / 10);
            str *= 2;
        } else {
            c.damage_weapon(str * 10);
            str /= 4;
        }
        c.hear_sound(11);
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

    tmp = MineWallData(it).hp() - str;
    if (tmp <= 0) {
        game().visibility.reset_go(it->x, it->y);
        game().map.remove_lights(it->x, it->y);

        tmp = mine_wall(it.nr(), 0, 0) + 1;

        game().visibility.reset_go(it->x, it->y);
        game().map.add_lights(it->x, it->y);
    } else {
        MineWallData(it).set_hp(tmp);
    }

    return 0;
}

static int fast_mine_wall_use(Character c, Item it)
{
    if (it->carried) {
        return 0;
    }

    fx_add_effect(FX_RESPAWNITEM, minutes(15), it->x, it->y, it->temp);

    game().visibility.reset_go(it->x, it->y);
    game().map.remove_lights(it->x, it->y);

    Tile::at(it->x, it->y)->it = 0;
    it->used = USE_EMPTY;

    game().visibility.reset_go(it->x, it->y);
    game().map.add_lights(it->x, it->y);

    return 1;
}

namespace {

/* mine wall (item_mines.cpp) */
const UserKind mine_wall_object{{.use_by = mine_wall_use}};
/* mine wall, fast (item_mines.cpp) */
const UserKind fast_mine_wall{{.use_by = fast_mine_wall_use}};
} // namespace

const ItemKind &mine_wall_kind = mine_wall_object;
const ItemKind &fast_mine_wall_kind = fast_mine_wall;
