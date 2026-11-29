/*
 * Skills and spells (skill_driver.cpp): the helpers other files use.
 */
#ifndef OPENMERC_SKILL_DRIVER_H
#define OPENMERC_SKILL_DRIVER_H

int spell_immunity(int power, int immun);
int friend_is_enemy(int cn, int cc);
void skill_driver(int cn, int nr);
void char_info(int cn, int co);
void item_info(int cn, int in, int look);
void spell_from_item(int cn, int in2);
int add_spell(int cn, int in);
void remove_spells(int cn);
int is_facing(int cn, int co);
int is_back(int cn, int co);
int skill_lookup(char *skill);
int chance_base(int cn, int skill, int d20, int power);
int player_or_ghost(int cn, int co);

#endif
