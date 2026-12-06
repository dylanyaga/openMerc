/*
 * IdentifySpell (game/skills/spell/identify/identify_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/identify/identify_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

void IdentifySpell::use(Character c) const
{
    int power;

    if (is_exhausted(c)) {
        return;
    }

    if (spellcost(c, cost())) {
        return;
    }

    Item it = c.hand().item();
    Character target;
    if (it && it.sane()) {
        power = it->power;
    } else {
        if ((target = Character(c->skill_target1))) {
            power = target->skill[SK_RESIST][ST_TOTAL];
        } else {
            target = c;
            power = 10;
        }
        it = Item();
    }

    if (c.chance_base(c->skill[SK_IDENT][ST_TOTAL], 18, power)) {
        return;
    }

    c.hear_sound(c.sound_of(SND_CAST));
    chlog(c.nr(), "Cast Identify");

    if (it) {
        it.identify_to(c, 0);
        it->flags ^= IF_IDENTIFIED;
        if (!it.has(IF_IDENTIFIED)) {
            c.log(1, "Identify data removed from item.\n");
        }
    } else {
        target.identify_to(c);
        target.show_effect(FX_GOODMAGIC);
    }

    add_exhaust(c, seconds(2));
    c.show_effect(FX_CASTERMAGIC);

    //      Character(cn)->errno=ERR_SUCCESS;
}

namespace {

const IdentifySpell identify{};

} // namespace

const Ability &identify_spell = identify;
