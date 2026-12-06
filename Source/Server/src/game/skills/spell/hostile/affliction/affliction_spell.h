/*
 * AfflictionSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_HOSTILE_AFFLICTION_AFFLICTION_SPELL_H
#define OPENMERC_SKILLS_SPELL_HOSTILE_AFFLICTION_AFFLICTION_SPELL_H

#include "game/skills/spell/hostile/hostile_spell.h"

/* a spell that puts a spell item on the enemy: the chosen target, else whom
   the caster attacks; also cast on those next to the caster who attack it */
class AfflictionSpell : public HostileSpell {
  public:
    void use(Character c) const final;
    int cast(Character c, Character target, int power) const final;

  protected:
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

#endif
