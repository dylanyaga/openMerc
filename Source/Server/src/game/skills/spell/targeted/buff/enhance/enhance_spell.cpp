/*
 * EnhanceSpell (game/skills/spell/targeted/buff/enhance/enhance_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/targeted/buff/enhance/enhance_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

namespace {

const EnhanceSpell enhance{};

} // namespace

const Ability &enhance_spell = enhance;
