/*
 * Spell (game/skills/spell/spell.h).
 */
#include <ctype.h>
#include "game/skills/spell/spell.h"
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"
#include "game/skills/spell_steps.h"

int Spell::cast(Character caster, Character target, int power) const
{
    return 0;
}

int Spell::npc_cost(Character caster) const
{
    return cost();
}
