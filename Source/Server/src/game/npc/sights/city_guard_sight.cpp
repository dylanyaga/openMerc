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
 * CityGuardSight (game/npc/sights/city_guard_sight.h; was npc_cityguard_see).
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/npc/sights/city_guard_sight.h"
#include "game/npc/driver.h"
#include "game/npc/npc.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/spell_steps.h"
#include "game/npc/frust.h"

int CityGuardSight::see(Npc npc, Character other) const
{
    int flag = city;

    if (other->any.group == GROUP_BLACK_STRONGHOLD) // shout if enemy in sight (!)
    {
        if (npc->npc_state.shout_time + minutes(3) < globals()->ticker) // shout every 180 seconds
        {
            npc->npc_state.shout_pos = 0;
            npc->npc_state.shout_time = globals()->ticker;
            npc.say_text(SAY_GUARD_SHOUT, other->name);
            npc.call_for_help();

            // shout for players too
            for (Character co : Character::all()) {
                if (co.is_played() && co->used == USE_ACTIVE && !co.has(CF_NOSHOUT)) {
                    if (flag) {
                        co.log(3, "Cityguard: \"The monsters are approaching the city! Alert!\"\n");
                    } else {
                        co.log(3, "Cityguard: \"The monsters are approaching the outpost! Alert!\"\n");
                    }
                }
            }
        }
    }

    return 0;
}
