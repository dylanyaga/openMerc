/*
 * BlastSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_HOSTILE_BLAST_BLAST_SPELL_H
#define OPENMERC_SKILLS_SPELL_HOSTILE_BLAST_BLAST_SPELL_H

#include "game/skills/spell/hostile/hostile_spell.h"

/* hurts the enemy (immunity, race and moon change the damage; mana goes by
   the damage, a third for a Harakim player), and, weaker, those next to the
   caster who attack it; a lagging target can't be blasted. Its own order of
   checks, kept as it always was. */
class BlastSpell final : public HostileSpell {
  public:
    void use(Character c) const override;
    /* the real cost goes by the damage done to the target; an NPC weighs a
       fifth of its skill */
    int npc_cost(Character caster) const override;

  protected:
    int skill() const override
    {
        return SK_BLAST;
    }
    const char *not_self() const override
    {
        return "You cannot blast yourself!\n";
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast blast on you but failed.\n";
    }

  private:
    /* the blast hitting co for dam */
    void hit(Character c, Character co, int dam) const;
};

#endif
