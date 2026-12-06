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
 * One class per file, each in its own folder inside its parent's:
 * spell/ (Spell; dispel/, ghost/, identify/, recall/, wimpy/: one-offs with
 * their own use()), spell/targeted/ (TargetedSpell: one use(); heal/,
 * buff/: BuffSpell, one cast() putting a spell item on the target: bless/,
 * enhance/, light/, magic_shield/, protect/), spell/hostile/ (HostileSpell:
 * the shared steps; blast/, affliction/: AfflictionSpell, one use() and
 * cast() for curse/ and stun/), skill/ (Skill; repair/, warcry/,
 * passive/: PassiveSkill, each overrides note(): casting/, fighting/,
 * immunity/, lock/, still/); their steps (mana, focus, exhaustion, power)
 * in spell_steps.h. In a family, each spell's class says what differs by
 * overriding the base's virtual methods.
 *
 * Adding one: a class in a new folder inside its parent's (a targeted,
 * buff or hostile spell overrides the base's methods; anything else its
 * own use()), its object and reference in its .cpp, the reference's
 * declaration in abilities.h and a row in skill_driver.cpp's table.
 */
#ifndef OPENMERC_ABILITY_H
#define OPENMERC_ABILITY_H

class Character;
class Spell;

class Ability {
  public:
    /* c uses it (c has the skill, and magic works here if it is magic) */
    virtual void use(Character c) const = 0;
    virtual bool magic() const = 0;

  protected:
    ~Ability() = default;
};

/* nullptr: this skill can't be used directly */
const Ability *ability(int nr);
/* the spell skill nr is; nullptr if it isn't one */
const Spell *spell(int nr);

#endif
