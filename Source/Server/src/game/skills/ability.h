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
 * What using a skill or spell does (skill_driver.cpp): every skill number
 * (SK_* in data.h) that can be used has an Ability, a stateless object.
 * skill_driver() finds it with ability(nr): a character without the skill,
 * or a number without an ability, gets "You cannot use this skill/spell.";
 * a magic ability fails where magic doesn't work (CF_NOMAGIC).
 *
 *   Spell         the magic ones (game/skills/spell.h); those with an effect
 *                 of their own also cast(caster, target, power), which spell
 *                 scrolls call
 *   Skill         the others (skill.h)
 *   PassiveSkill  skills that work by themselves: using one tells the player
 *                 its note
 *
 * A spell has its procedure as a part, not a base class: Targeted (targeted.h:
 * the good spells) or Hostile (hostile.h: the spells against an enemy). The
 * spells that only differ in values are objects of one class (BuffSpell,
 * AfflictionSpell, PassiveSkill), built from named parts; one with its own
 * code has its own class. Files: targeted_spells.cpp (buffs, heal),
 * hostile_spells.cpp (curse, stun, blast), spells.cpp (the one-offs),
 * skills.cpp; the steps (mana, focus, exhaustion, power) in spell_steps.h.
 *
 * Adding one: its object (or class) in its family's file, its reference in
 * abilities.h and a row in skill_driver.cpp's table.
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
