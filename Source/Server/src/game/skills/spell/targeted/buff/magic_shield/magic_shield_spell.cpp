/*
 * MagicShieldSpell (game/skills/spell/targeted/buff/magic_shield/magic_shield_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/targeted/buff/magic_shield/magic_shield_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

int MagicShieldSpell::fill(Item it, Character c, int power) const
{
    it->duration = it->active = spell_race_mod(power * 256, c->kindred);
    apply(it, power);
    it->power = it->active / 256;
    return power;
}

namespace {

const MagicShieldSpell magic_shield{};

} // namespace

const Ability &magic_shield_spell = magic_shield;
