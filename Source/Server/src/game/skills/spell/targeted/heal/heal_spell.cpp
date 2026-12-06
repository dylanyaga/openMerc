/*
 * HealSpell (game/skills/spell/targeted/heal/heal_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/targeted/heal/heal_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

int HealSpell::cast(Character c, Character target, int power) const
{
    return tell_good(c, target, power, [&](Character who) {
        if (who != c) {
            who->a_hp += spell_race_mod(power * 2500, c->kindred);
        } else {
            who->a_hp += power * 2500;
        }
        if (target->a_hp > to_milli(target->hp[ST_TOTAL])) {
            target->a_hp = to_milli(target->hp[ST_TOTAL]);
        }
        return true;
    });
}

namespace {

const HealSpell heal{};

} // namespace

const Ability &heal_spell = heal;
