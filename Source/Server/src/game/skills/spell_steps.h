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
 * The steps spells and skills are made of (spell_steps.cpp), for the
 * abilities in game/skills/ (targeted.h, hostile.h, the *_spells.cpp, skills.cpp, skill_driver.cpp); spell_immunity also for
 * NPCs choosing a spell. Each step that fails tells cn why.
 */
#ifndef OPENMERC_SPELL_STEPS_H
#define OPENMERC_SPELL_STEPS_H

class Character;

/* pays cost mana (less with Concentrate); -1: cn hasn't enough */
int spellcost(Character cn, int cost);
/* pays points of endurance; -1: cn hasn't enough (and is told too_exhausted) */
int pay_endurance(Character cn, int points, const char *too_exhausted);
/* the focus roll against d20 (luck lowers it); -1: cn lost focus */
int chance(Character cn, int d20);
/* power left after the target's immunity (at least 1) */
int spell_immunity(int power, int immun);
/* power changed by the caster's kindred and the moon */
int spell_race_mod(int power, int kindred);
/* 1: cn is still exhausted from the last spell (and is told) */
int is_exhausted(Character cn);
/* cn is exhausted for len ticks (a spell item, temp SK_BLAST) */
void add_exhaust(Character cn, int len);
/* the most a buff on cn can be: the sum of cn's bare attributes */
int spellpower(Character cn);

#endif
