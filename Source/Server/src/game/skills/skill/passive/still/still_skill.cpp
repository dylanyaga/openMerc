/*
 * StillSkill (game/skills/skill/passive/still/still_skill.h).
 */
#include "core/server.h"
#include "game/skills/skill/passive/still/still_skill.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

namespace {

const StillSkill still{};

} // namespace

const Ability &still_skill = still;
