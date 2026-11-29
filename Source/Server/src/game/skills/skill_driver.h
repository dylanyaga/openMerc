/*
 * Skills and spells (skill_driver.cpp): the helpers other files use; the
 * per-character ones are Character methods (core/entity/character.h).
 */
#ifndef OPENMERC_SKILL_DRIVER_H
#define OPENMERC_SKILL_DRIVER_H

int spell_immunity(int power, int immun);
int skill_lookup(char *skill);

#endif
