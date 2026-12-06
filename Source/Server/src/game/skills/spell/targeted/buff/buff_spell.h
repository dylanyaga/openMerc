/*
 * BuffSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_TARGETED_BUFF_BUFF_SPELL_H
#define OPENMERC_SKILLS_SPELL_TARGETED_BUFF_BUFF_SPELL_H

#include "game/skills/spell/targeted/targeted_spell.h"

/* a good spell that puts a spell item on its target */
class BuffSpell : public TargetedSpell {
  public:
    int cast(Character c, Character target, int power) const final;

  protected:
    /* the spell item's name and sprite[1] */
    virtual const char *item_name() const = 0;
    virtual int sprite() const = 0;
    /* named in the log when no item could be made */
    virtual const char *where() const = 0;
    /* weakened to what the target can bear (spellpower) */
    virtual bool capped() const
    {
        return true;
    }
    /* how long it lasts */
    virtual int duration() const
    {
        return minutes(10);
    }
    /* what it gives, on the item, at this power */
    virtual void apply(Item it, int power) const = 0;
    /* the item's power, duration and what it gives from the caster's power
       (race and moon change it); returns the power the target's Sense is
       held against */
    virtual int fill(Item it, Character c, int power) const;
};

#endif
