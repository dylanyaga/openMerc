/*
 * BlastSpell (game/skills/spell/hostile/blast/blast_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/hostile/blast/blast_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

int BlastSpell::npc_cost(Character caster) const
{
    return caster->skill[SK_BLAST][ST_TOTAL] / 5;
}

void BlastSpell::use(Character c) const
{
    int dam, power, cost;

    Character target = target_of(c);

    if (!in_sight(c, target)) {
        return;
    }

    if (at_self(c, target)) {
        return;
    }

    if (target.has(CF_STONED)) {
        c.log(0, "Your target is lagging. Try again later.\n");
        return;
    }

    if (!may_attack(c, target)) {
        return;
    }

    /* CS, 000209: Remember PvP attacks */
    c.remember_pvp(target);
    if (is_exhausted(c)) {
        return;
    }

    power = c->skill[SK_BLAST][ST_TOTAL];

    power = spell_race_mod(spell_immunity(power, target->skill[SK_IMMUN][ST_TOTAL]), c->kindred);

    dam = power * 2;

    cost = dam / 8 + 5;
    if (c.is_player() && (c->kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM))) {
        cost /= 3;
    }

    if (spellcost(c, cost)) {
        return;
    }

    if (chance(c, 18)) {
        tell_failed(c, target, c->skill[SK_BLAST][ST_TOTAL]);
        return;
    }

    game().map.area_sound(target, Character(), target->x, target->y, c.sound_of(SND_BLAST));
    target.hear_sound(c.sound_of(SND_BLAST));

    hit(c, target, dam);

    dam = dam / 2 + dam / 4;

    /* and, weaker, those next to the caster who attack it */
    side_attackers(c, target, [&](Character co) { hit(c, co, dam); });

    add_exhaust(c, seconds(6));

    c.show_effect(FX_CASTERMAGIC);
}

void BlastSpell::hit(Character c, Character co, int dam) const
{
    chlog(c.nr(), "Cast Blast on %s", co->name);

    int tmp = co.hurt(c, dam, 1);

    if (tmp < 1) {
        c.log(0, "You cannot penetrate %s's armor.\n", co->reference);
    } else {
        c.log(1, "You blast %s for %d HP.\n", co->reference, tmp);
    }

    co.show_effect(FX_EVILMAGIC);
}

namespace {

const BlastSpell blast{};

} // namespace

const Ability &blast_spell = blast;
