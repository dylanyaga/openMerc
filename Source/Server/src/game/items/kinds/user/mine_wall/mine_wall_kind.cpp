/*
 * MineWallKind (game/items/kinds/user/mine_wall/mine_wall_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/mine_wall/mine_wall_kind.h"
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

int MineWallKind::use_by(Character c, Item it) const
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
