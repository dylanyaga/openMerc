/*
 * BlessSpell (game/skills/spell/targeted/buff/bless/bless_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/targeted/buff/bless/bless_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

void BlessSpell::apply(Item it, int power) const
{
    for (int n = 0; n < MAXATTRIB; n++) {
        it->attrib[n][IB_ACTIVE] = power / 5 + 3;
    }
}

namespace {

const BlessSpell bless{};

} // namespace

const Ability &bless_spell = bless;
