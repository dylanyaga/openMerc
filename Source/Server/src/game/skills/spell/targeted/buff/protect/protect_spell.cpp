/*
 * ProtectSpell (game/skills/spell/targeted/buff/protect/protect_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/targeted/buff/protect/protect_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

namespace {

const ProtectSpell protect{};

} // namespace

const Ability &protect_spell = protect;
