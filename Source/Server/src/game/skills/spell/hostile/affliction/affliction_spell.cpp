/*
 * AfflictionSpell (game/skills/spell/hostile/affliction/affliction_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/hostile/affliction/affliction_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

void AfflictionSpell::use(Character c) const
{
    Character target = target_of(c);

    if (at_self(c, target)) {
        return;
    }

    if (!in_sight(c, target)) {
        return;
    }

    /* CS, 000209: Remember PvP attacks */
    c.remember_pvp(target);
    if (is_exhausted(c)) {
        return;
    }

    if (pay_before_may_attack() && spellcost(c, cost())) {
        return;
    }

    if (!may_attack(c, target)) {
        return;
    }

    if (!pay_before_may_attack() && spellcost(c, cost())) {
        return;
    }

    int level = c->skill[skill()][ST_TOTAL];
    if (c.chance_base(level, d20(), target->skill[SK_RESIST][ST_TOTAL])) {
        tell_failed(c, target, level);
        return;
    }

    if (target.has(CF_IMMORTAL)) {
        c.log(0, "You lost your focus.\n");
        return;
    }

    cast(c, target, level);

    /* and those next to the caster who attack it */
    side_attackers(c, target, [&](Character co) {
        if (level + RANDOM(20) > co->skill[SK_RESIST][ST_TOTAL] + RANDOM(20)) {
            cast(c, co, level);
        }
    });

    c.show_effect(FX_CASTERMAGIC);

    add_exhaust(c, exhaust());
}

int AfflictionSpell::cast(Character c, Character target, int power) const
{
    if (target.has(CF_IMMORTAL)) {
        return 0;
    }

    Item spell_item = Item::create_or_log(IT_BLANK, where());
    if (!spell_item) {
        return 0;
    }

    power = spell_immunity(power, target->skill[SK_IMMUN][ST_TOTAL]);

    power = spell_race_mod(power, c->kindred);
    copy_text(spell_item->name, item_name());
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = sprite();
    spell_item->temp = skill();
    spell_item->power = power;
    apply(spell_item, power);

    auto give = [&]() {
        if (!target.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return false;
        }
        return true;
    };

    if (!tell_before_adding() && !give()) {
        return 0;
    }
    if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
        target.log(1, cast_on_you(), c->reference);
    } else {
        target.log(0, "%s", felt());
    }
    c.log(1, seen(), seen_by_reference() ? target->reference : target->name);
    if (!target.is_ignoring_spells()) {
        target.notice_got_hit(c, 0);
    }
    c.notice_did_hit(target, 0);
    target.hear_sound(c.sound_of(SND_HOSTILE_SPELL));
    c.hear_sound(c.sound_of(SND_CAST));
    chlog(c.nr(), chlog_on(), target->name);
    if (tell_before_adding() && !give()) {
        return 0;
    }

    target.show_effect(FX_EVILMAGIC);

    return 1;
}
