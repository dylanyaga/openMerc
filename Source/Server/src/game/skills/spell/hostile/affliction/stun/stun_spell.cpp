/*
 * StunSpell (game/skills/spell/hostile/affliction/stun/stun_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/hostile/affliction/stun/stun_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

namespace {

const StunSpell stun{};

} // namespace

const Ability &stun_spell = stun;
