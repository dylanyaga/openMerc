/*
 * Lab9SwitchKind (game/items/kinds/lab9_switch/lab9_switch_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/lab9_switch/lab9_switch_kind.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"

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
