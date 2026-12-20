/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The spells against an enemy (game/skills/hostile.h): the afflictions, which
 * put a spell item on the enemy (AfflictionSpell, one use() and cast(): curse,
 * stun), and blast.
 */
#include "core/server.h"
#include "game/skills/abilities.h"
#include "game/skills/hostile.h"
#include "Common/spell_visuals.h"
#include "game/skills/spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

namespace {

/* a spell that puts a spell item on the enemy: the chosen target, else whom
   the caster attacks; also cast on those next to the caster who attack it */
class AfflictionSpell final : public Spell {
  public:
    struct Parts {
        Hostile hostile;
        /* the mana, the focus roll's d20 against the target's Resist, and the
           ticks of exhaustion after it */
        int cost;
        int d20;
        int exhaust;
        /* Spell::queue_flag() */
        int queue_flag;
        /* the order quirks kept: Curse pays its mana before the may-attack check
           (a refused curse costs mana), Stun after; Stun tells and angers the
           target before adding the spell (so even when it doesn't take), Curse
           only once it took */
        bool pay_before_may_attack;
        bool tell_before_adding;
        /* the spell item's name and sprite[1] */
        const char *item_name;
        int sprite;
        /* named in the log when no item could be made */
        const char *where;
        /* what it takes and how long, on the item, at this power */
        void (*apply)(Item it, int power);
        /* the texts; "%s" is the caster's reference in cast_on_you, the
           target in seen and chlog_on */
        /* to a target who senses the caster */
        const char *cast_on_you;
        /* to a target who doesn't */
        const char *felt;
        /* to the caster about the target */
        const char *seen;
        /* seen names the target by reference, not name */
        bool seen_by_reference = false;
        /* the caster's chlog line */
        const char *chlog_on;
        /* the picture the target is shown on top of the evil glow (SPELL_VISUAL_*, none = the glow alone) */
        int visual = 0;
        /* the picture the caster is shown, the same way */
        int cast_visual = 0;
    };

    constexpr explicit AfflictionSpell(const Parts &p) : p_(p)
    {}
    void use(Character c) const override;
    int cost() const override
    {
        return p_.cost;
    }
    int cast(Character c, Character target, int power) const override;
    /* a scroll's focus roll first; a lost focus still uses up a charge */
    int scroll_cast(Character c, Character target, int power) const override
    {
        if (c.chance_base(power, p_.d20, target->skill[SK_RESIST][ST_TOTAL])) {
            return 1;
        }
        const int took = cast(c, target, power);
        if (took) {
            c.show_spell_visual(p_.cast_visual); /* as use() does */
        }
        return took;
    }
    bool hostile() const override
    {
        return true;
    }
    int queue_flag() const override
    {
        return p_.queue_flag;
    }

  private:
    Parts p_;
};

void AfflictionSpell::use(Character c) const
{
    Character target = Hostile::target_of(c);

    if (p_.hostile.at_self(c, target)) {
        return;
    }

    if (!Hostile::in_sight(c, target)) {
        return;
    }

    /* CS, 000209: Remember PvP attacks */
    c.remember_pvp(target);
    if (is_exhausted(c)) {
        return;
    }

    if (p_.pay_before_may_attack && spellcost(c, p_.cost)) {
        return;
    }

    if (!Hostile::may_attack(c, target)) {
        return;
    }

    if (!p_.pay_before_may_attack && spellcost(c, p_.cost)) {
        return;
    }

    int level = c->skill[p_.hostile.skill][ST_TOTAL];
    if (c.chance_base(level, p_.d20, target->skill[SK_RESIST][ST_TOTAL])) {
        p_.hostile.tell_failed(c, target, level);
        return;
    }

    if (target.has(CF_IMMORTAL)) {
        c.log(0, "You lost your focus.\n");
        return;
    }

    cast(c, target, level);

    /* and those next to the caster who attack it */
    Hostile::side_attackers(c, target, [&](Character co) {
        if (level + RANDOM(20) > co->skill[SK_RESIST][ST_TOTAL] + RANDOM(20)) {
            cast(c, co, level);
        }
    });

    c.show_effect(FX_CASTERMAGIC);
    c.show_spell_visual(p_.cast_visual);

    add_exhaust(c, p_.exhaust);
}

int AfflictionSpell::cast(Character c, Character target, int power) const
{
    if (target.has(CF_IMMORTAL)) {
        return 0;
    }

    Item spell_item = Item::create_or_log(IT_BLANK, p_.where);
    if (!spell_item) {
        return 0;
    }

    power = spell_immunity(power, target->skill[SK_IMMUN][ST_TOTAL]);

    power = spell_race_mod(power, c->kindred);
    copy_text(spell_item->name, p_.item_name);
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = p_.sprite;
    spell_item->temp = p_.hostile.skill;
    spell_item->power = power;
    p_.apply(spell_item, power);

    auto give = [&]() {
        if (!target.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return false;
        }
        return true;
    };

    if (!p_.tell_before_adding && !give()) {
        return 0;
    }
    if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
        target.log(1, p_.cast_on_you, c->reference);
    } else {
        target.log(0, "%s", p_.felt);
    }
    c.log(1, p_.seen, p_.seen_by_reference ? target->reference : target->name);
    if (!target.is_ignoring_spells()) {
        target.notice_got_hit(c, 0);
    }
    c.notice_did_hit(target, 0);
    target.hear_sound(c.sound_of(SND_HOSTILE_SPELL));
    c.hear_sound(c.sound_of(SND_CAST));
    chlog(c.nr(), p_.chlog_on, target->name);
    if (p_.tell_before_adding && !give()) {
        return 0;
    }

    target.show_effect(FX_EVILMAGIC);
    target.show_spell_visual(p_.visual);

    return 1;
}

const AfflictionSpell curse{{
        .hostile = {.skill = SK_CURSE,
                    .not_self = "You cannot curse yourself!\n",
                    .failed_seen = "%s tried to cast curse on you but failed.\n"},
        .cost = 35,
        .d20 = 10,
        .exhaust = seconds(4),
        .queue_flag = SP_CURSE,
        .pay_before_may_attack = true,
        .tell_before_adding = false,
        .item_name = "Curse",
        .sprite = 89,
        .where = "spell_curse",
        .apply =
                [](Item it, int power) {
                    for (int n = 0; n < MAXATTRIB; n++) {
                        it->attrib[n][IB_ACTIVE] = -(power / 3); //(power/3+10);
                    }
                    it->duration = it->active = minutes(2);
                },
        .cast_on_you = "%s cast curse on you.\n",
        .felt = "You have been cursed.\n",
        .seen = "%s was cursed.\n",
        .chlog_on = "Cast Curse on %s",
        .visual = SPELL_VISUAL_CURSE,
        .cast_visual = SPELL_VISUAL_CURSE_CAST,
}};

const AfflictionSpell stun{{
        .hostile = {.skill = SK_STUN,
                    .not_self = "You cannot stun yourself!\n",
                    .failed_seen = "%s tried to cast stun on you but failed.\n"},
        .cost = 20,
        .d20 = 12,
        .exhaust = seconds(3),
        .queue_flag = SP_STUN,
        .pay_before_may_attack = false,
        .tell_before_adding = true,
        .item_name = "Stun",
        .sprite = 91,
        .where = "skill_stun",
        .apply = [](Item it, int power) { it->duration = it->active = power + TICKS; },
        .cast_on_you = "%s cast stun on you.\n",
        .felt = "You have been stunned.\n",
        .seen = "%s was stunned.\n",
        .seen_by_reference = true,
        .chlog_on = "Cast Stun on %s",
        .visual = SPELL_VISUAL_STUN,
        .cast_visual = SPELL_VISUAL_STUN_CAST,
}};

constexpr Hostile blast_hostile{
        .skill = SK_BLAST,
        .not_self = "You cannot blast yourself!\n",
        .failed_seen = "%s tried to cast blast on you but failed.\n",
};

/* hurts the enemy (immunity, race and moon change the damage; mana goes by
   the damage, a third for a Harakim player), and, weaker, those next to the
   caster who attack it; a lagging target can't be blasted. Its own order of
   checks, kept as it always was. */
class BlastSpell final : public Spell {
  public:
    void use(Character c) const override;
    /* the real cost goes by the damage done to the target; an NPC weighs a
       fifth of its skill */
    int npc_cost(Character caster) const override;

  private:
    /* the blast hitting co for dam */
    void hit(Character c, Character co, int dam) const;
};

int BlastSpell::npc_cost(Character caster) const
{
    return caster->skill[SK_BLAST][ST_TOTAL] / 5;
}

void BlastSpell::use(Character c) const
{
    int dam, power, cost;

    Character target = Hostile::target_of(c);

    if (!Hostile::in_sight(c, target)) {
        return;
    }

    if (blast_hostile.at_self(c, target)) {
        return;
    }

    if (target.has(CF_STONED)) {
        c.log(0, "Your target is lagging. Try again later.\n");
        return;
    }

    if (!Hostile::may_attack(c, target)) {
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
        blast_hostile.tell_failed(c, target, c->skill[SK_BLAST][ST_TOTAL]);
        return;
    }

    game().map.area_sound(target, Character(), target->x, target->y, c.sound_of(SND_BLAST));
    target.hear_sound(c.sound_of(SND_BLAST));

    hit(c, target, dam);

    dam = dam / 2 + dam / 4;

    /* and, weaker, those next to the caster who attack it */
    Hostile::side_attackers(c, target, [&](Character co) { hit(c, co, dam); });

    add_exhaust(c, seconds(6));

    c.show_effect(FX_CASTERMAGIC);
    c.show_spell_visual(SPELL_VISUAL_BLAST_CAST);
}

void BlastSpell::hit(Character c, Character co, int dam) const
{
    chlog(c.nr(), "Cast Blast on %s", co->name);

    const int x = co->x, y = co->y;
    int tmp = co.hurt(c, dam, 1);

    if (tmp < 1) {
        c.log(0, "You cannot penetrate %s's armor.\n", co->reference);
    } else {
        c.log(1, "You blast %s for %d HP.\n", co->reference, tmp);
    }

    co.show_effect(FX_EVILMAGIC);
    /* the killed are soon gone from the tile (a player at once, to the temple): the picture stays where they stood */
    if (co.has(CF_BODY) || co->used != USE_ACTIVE || co->x != x || co->y != y) {
        fx_add_effect(FX_SPELLVISUAL, 0, x, y, SPELL_VISUAL_BLAST_KILL);
    } else {
        co.show_spell_visual(SPELL_VISUAL_BLAST);
    }
}

const BlastSpell blast{};

} // namespace

const Ability &curse_spell = curse;
const Ability &stun_spell = stun;
const Ability &blast_spell = blast;
