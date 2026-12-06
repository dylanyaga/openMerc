/*
 * CurseSpell (game/skills/spell/hostile/affliction/curse/curse_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/hostile/affliction/curse/curse_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

void CurseSpell::apply(Item it, int power) const
{
    for (int n = 0; n < MAXATTRIB; n++) {
        it->attrib[n][IB_ACTIVE] = -(power / 3); //(power/3+10);
    }
    it->duration = it->active = minutes(2);
}

namespace {

const CurseSpell curse{};

} // namespace

const Ability &curse_spell = curse;
