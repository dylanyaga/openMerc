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
 * Spell (game/skills/ability.h): the magic abilities.
 */
#ifndef OPENMERC_SKILLS_SPELL_H
#define OPENMERC_SKILLS_SPELL_H

#include "core/entity.h"
#include "game/skills/ability.h"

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
    /* a spell scroll holding this spell, read at target; not 0 = a charge is
       used up. The default: no scroll casts it */
    virtual int scroll_cast(Character, Character, int) const
    {
        return 0;
    }
    /* it goes against an enemy: a scroll asks may_attack, where for other
       spells it turns away from anyone not a friend */
    virtual bool hostile() const
    {
        return false;
    }
    /* the SP_* bit an NPC marks its target with while this spell is queued on
       it, so that no other NPC casts it too; 0 = none */
    virtual int queue_flag() const
    {
        return 0;
    }
    /* the mana a cast pays; the default: no fixed cost (9999) */
    virtual int cost() const
    {
        return 9999;
    }
    /* the mana an NPC expects it to cost when choosing a spell (try_spell,
       can_spell, help_friend's budget); the default: cost() */
    virtual int npc_cost(Character caster) const;
};

#endif
