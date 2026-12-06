/*
 * CityGuardSight (game/npc/sights/city_guard/city_guard_sight.h; was npc_cityguard_see).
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
#include "game/npc/sights/city_guard/city_guard_sight.h"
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

    if (other.data(CHD_GROUP) == 27) // shout if enemy in sight (!)
    {
        if (npc.data(NPD_SHOUTTIME) + minutes(3) < globals()->ticker) // shout every 180 seconds
        {
            npc.set_data(NPD_SHOUTPOS, 0);
            npc.set_data(NPD_SHOUTTIME, globals()->ticker);
            npc.say_text(4, other->name);
            npc.call_for_help();

            // shout for players too
            for (Character co : Character::all()) {
                if (co.has(CF_PLAYER | CF_USURP) && co->used == USE_ACTIVE && !co.has(CF_NOSHOUT)) {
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
