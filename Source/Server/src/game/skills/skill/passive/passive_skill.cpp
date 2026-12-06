/*
 * PassiveSkill (game/skills/skill/passive/passive_skill.h).
 */
#include "core/server.h"
#include "game/skills/skill/passive/passive_skill.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

void PassiveSkill::use(Character c) const
{
    c.log(0, "%s", note());
}
