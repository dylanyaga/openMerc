/*
 * What using a skill or spell does (skill_driver.cpp): every skill number
 * (SK_* in data.h) that can be used has an Ability, a stateless object.
 * skill_driver() finds it with ability(nr): a character without the skill,
 * or a number without an ability, gets "You cannot use this skill/spell.";
 * a magic ability fails where magic doesn't work (CF_NOMAGIC).
 *
 *   Spell         the magic ones; those with an effect of their own also
 *                 cast(caster, target, power), which spell scrolls call
 *   Skill         the others (repair, warcry)
 *   PassiveSkill  skills that work by themselves: using one tells the
 *                 player its note
 *
 * The families (game/skills/): spells_buff.cpp (TargetedSpell: one use();
 * BuffSpell: one cast() putting a spell item on the target; Heal),
 * spells_hostile.cpp (HostileSpell: the shared steps; AfflictionSpell: one
 * use() and cast() for Curse and Stun; Blast with its own use()),
 * spells_other.cpp (the one-offs), skills.cpp (Repair, Warcry); their steps
 * (mana, focus, exhaustion, power) in spell_steps.h. In a family, each
 * spell's class says what differs by overriding the base's virtual methods.
 *
 * Adding one: a class in its family's file (a targeted, buff or hostile
 * spell overrides the base's methods; anything else its own use()), its
 * object's reference in abilities.h and a row in skill_driver.cpp's table.
 */
#ifndef OPENMERC_ABILITY_H
#define OPENMERC_ABILITY_H

class Character;

class Ability {
  public:
    /* c uses it (c has the skill, and magic works here if it is magic) */
    virtual void use(Character c) const = 0;
    virtual bool magic() const = 0;

  protected:
    ~Ability() = default;
};

class Spell : public Ability {
  public:
    bool magic() const final
    {
        return true;
    }
    /* the spell's effect on target with this power, without the costs and
       chances of using it (also for scrolls); 1 = it took. The default:
       the spell has no separate effect (returns 0). */
    virtual int cast(Character caster, Character target, int power) const;
};

class Skill : public Ability {
  public:
    bool magic() const final
    {
        return false;
    }
};

class PassiveSkill final : public Skill {
  public:
    constexpr explicit PassiveSkill(const char *note) : note_(note)
    {}
    void use(Character c) const override; /* tells c the note */
    const char *note() const
    {
        return note_;
    }

  private:
    const char *note_;
};

/* nullptr: this skill can't be used directly */
const Ability *ability(int nr);
/* the spell skill nr is; nullptr if it isn't one */
const Spell *spell(int nr);

#endif
