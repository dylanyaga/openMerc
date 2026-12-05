/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/*
 * The spells against an enemy: Curse and Stun. HostileSpell's use() and
 * cast() go the same way for both; each spell's class says what differs by
 * overriding their virtual methods. skill_driver.cpp's table points to them
 * (abilities.h).
 */
#include "core/server.h"
#include "game/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

namespace {

/* a spell against an enemy: the chosen target, else whom the caster
   attacks; also cast on those next to the caster who attack it */
class HostileSpell : public Spell {
  public:
    void use(Character c) const final;
    int cast(Character c, Character target, int power) const final;

  protected:
    /* the skill (its level is the power), and the spell item's temp */
    virtual int skill() const = 0;
    /* mana */
    virtual int cost() const = 0;
    /* the focus roll's d20 against the target's Resist */
    virtual int d20() const = 0;
    /* ticks of exhaustion after it */
    virtual int exhaust() const = 0;
    /* the order quirks kept: Curse pays its mana before the may-attack check
       (a refused curse costs mana), Stun after; Stun tells and angers the
       target before adding the spell (so even when it doesn't take), Curse
       only once it took */
    virtual bool pay_before_may_attack() const = 0;
    virtual bool tell_before_adding() const = 0;

    /* the spell item's name and sprite[1] */
    virtual const char *item_name() const = 0;
    virtual int sprite() const = 0;
    /* named in the log when no item could be made */
    virtual const char *where() const = 0;
    /* what it takes and how long, on the item, at this power */
    virtual void apply(Item it, int power) const = 0;

    /* the texts; "%s" is the caster's reference in failed_seen and
       cast_on_you, the target in seen and chlog_on */
    /* to a caster aiming at himself */
    virtual const char *not_self() const = 0;
    /* to a target who senses a failed cast */
    virtual const char *failed_seen() const = 0;
    /* to a target who senses the caster */
    virtual const char *cast_on_you() const = 0;
    /* to a target who doesn't */
    virtual const char *felt() const = 0;
    /* to the caster about the target */
    virtual const char *seen() const = 0;
    /* seen names the target by reference, not name */
    virtual bool seen_by_reference() const
    {
        return false;
    }
    /* the caster's chlog line */
    virtual const char *chlog_on() const = 0;
};

class CurseSpell final : public HostileSpell {
  protected:
    int skill() const override
    {
        return SK_CURSE;
    }
    int cost() const override
    {
        return 35;
    }
    int d20() const override
    {
        return 10;
    }
    int exhaust() const override
    {
        return seconds(4);
    }
    bool pay_before_may_attack() const override
    {
        return true;
    }
    bool tell_before_adding() const override
    {
        return false;
    }
    const char *item_name() const override
    {
        return "Curse";
    }
    int sprite() const override
    {
        return 89;
    }
    const char *where() const override
    {
        return "spell_curse";
    }
    void apply(Item it, int power) const override;
    const char *not_self() const override
    {
        return "You cannot curse yourself!\n";
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast curse on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast curse on you.\n";
    }
    const char *felt() const override
    {
        return "You have been cursed.\n";
    }
    const char *seen() const override
    {
        return "%s was cursed.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Curse on %s";
    }
};

class StunSpell final : public HostileSpell {
  protected:
    int skill() const override
    {
        return SK_STUN;
    }
    int cost() const override
    {
        return 20;
    }
    int d20() const override
    {
        return 12;
    }
    int exhaust() const override
    {
        return seconds(3);
    }
    bool pay_before_may_attack() const override
    {
        return false;
    }
    bool tell_before_adding() const override
    {
        return true;
    }
    const char *item_name() const override
    {
        return "Stun";
    }
    int sprite() const override
    {
        return 91;
    }
    const char *where() const override
    {
        return "skill_stun";
    }
    void apply(Item it, int power) const override
    {
        it->duration = it->active = power + TICKS;
    }
    const char *not_self() const override
    {
        return "You cannot stun yourself!\n";
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast stun on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast stun on you.\n";
    }
    const char *felt() const override
    {
        return "You have been stunned.\n";
    }
    const char *seen() const override
    {
        return "%s was stunned.\n";
    }
    bool seen_by_reference() const override
    {
        return true;
    }
    const char *chlog_on() const override
    {
        return "Cast Stun on %s";
    }
};

} // namespace

int HostileSpell::cast(Character c, Character target, int power) const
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

void HostileSpell::use(Character c) const
{
    Character target(c->skill_target1);
    if (target) {
        ;
    } else if (c->attack_cn != 0) {
        target = Character(c->attack_cn);
    } else {
        target = c;
    }

    if (c == target) {
        c.log(0, "%s", not_self());
        return;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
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

    if (!c.may_attack(target, 1)) {
        chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
        return;
    }

    if (!pay_before_may_attack() && spellcost(c, cost())) {
        return;
    }

    int level = c->skill[skill()][ST_TOTAL];
    if (c.chance_base(level, d20(), target->skill[SK_RESIST][ST_TOTAL])) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > level + 5) {
            target.log(0, failed_seen(), c->reference);
            if (!target.is_ignoring_spells()) {
                target.notice_got_miss(c);
            }
        }
        return;
    }

    if (target.has(CF_IMMORTAL)) {
        c.log(0, "You lost your focus.\n");
        return;
    }

    cast(c, target, level);

    /* and those next to the caster who attack it */
    for (int off : {1, -1, MAPX, -MAPX}) {
        Character co = Tile(c.pos() + off).character();
        if (co && co->attack_cn == c.nr() && target != co) {
            if (level + RANDOM(20) > co->skill[SK_RESIST][ST_TOTAL] + RANDOM(20)) {
                cast(c, co, level);
            }
        }
    }

    c.show_effect(FX_CASTERMAGIC);

    add_exhaust(c, exhaust());
}

void CurseSpell::apply(Item it, int power) const
{
    for (int n = 0; n < MAXATTRIB; n++) {
        it->attrib[n][IB_ACTIVE] = -(power / 3); //(power/3+10);
    }
    it->duration = it->active = minutes(2);
}

namespace {

const CurseSpell curse{};
const StunSpell stun{};

} // namespace

const Ability &curse_spell = curse;
const Ability &stun_spell = stun;
