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
 * The abilities each family file of game/skills/ defines, for the table of
 * usable skills in skill_driver.cpp (ability(), spell()).
 */
#ifndef OPENMERC_ABILITIES_H
#define OPENMERC_ABILITIES_H

#include "game/skills/ability.h"

/* targeted_spells.cpp */
extern const Ability &light_spell;
extern const Ability &protect_spell;
extern const Ability &enhance_spell;
extern const Ability &bless_spell;
extern const Ability &magic_shield_spell;
extern const Ability &heal_spell;

/* hostile_spells.cpp */
extern const Ability &curse_spell;
extern const Ability &stun_spell;
extern const Ability &blast_spell;

/* spells.cpp */
extern const Ability &identify_spell;
extern const Ability &recall_spell;
extern const Ability &dispel_spell;
extern const Ability &wimpy_spell;
extern const Ability &ghost_spell;

/* skills.cpp */
extern const Ability &repair_skill;
extern const Ability &warcry_skill;
extern const Ability &lock_skill;
extern const Ability &immunity_skill;
extern const Ability &still_skill;
extern const Ability &fighting_skill;
extern const Ability &casting_skill;

#endif
