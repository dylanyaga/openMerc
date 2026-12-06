/*
 * BuffSpell (game/skills/spell/targeted/buff/buff_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/targeted/buff/buff_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

/* power, weakened to what target can bear (spellpower), saying so */
static int capped_power(Character c, Character target, int power)
{
    int tmp;

    if (power > (tmp = spellpower(target))) {
        if (c != target) {
            c.log(1, "Seeing that %s is not powerful enough for your spell, you reduced its strength.\n",
                  target->reference);
        } else {
            c.log(1, "You are not powerful enough to use the full strength of this spell.\n");
        }
        power = tmp;
    }
    return power;
}

int BuffSpell::cast(Character c, Character target, int power) const
{
    Item spell_item = Item::create_or_log(IT_BLANK, where());
    if (!spell_item) {
        return 0;
    }

    if (capped()) {
        power = capped_power(c, target, power);
    }

    copy_text(spell_item->name, item_name());
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = sprite();
    spell_item->temp = skill();
    power = fill(spell_item, c, power);

    return tell_good(c, target, power, [&](Character who) {
        if (!who.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return false;
        }
        return true;
    });
}

int BuffSpell::fill(Item it, Character c, int power) const
{
    power = spell_race_mod(power, c->kindred);
    apply(it, power);
    it->duration = it->active = duration();
    it->power = power;
    return power;
}
