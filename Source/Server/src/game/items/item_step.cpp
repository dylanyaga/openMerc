/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Items that act when stepped on: traps, portals, teleport tiles, fire floors. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/items/items.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"

/* traps:
   data[0] = type
 */

int Item::step_on(Character c) const
{
    return item_kind(driver()).step(c, *this);
}

void Item::step_off(Character c) const
{
    item_kind(driver()).step_off(c, *this);
}
