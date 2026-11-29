/*
 * The god commands' work (god.cpp); the # commands themselves are
 * game/commands.cpp's table.
 */
#ifndef OPENMERC_GOD_H
#define OPENMERC_GOD_H

class Character;

void god_look_depot(Character cn, const char *cv);
void god_look_inventory(Character cn, const char *cv);
void god_look_equipment(Character cn, const char *cv);
void god_steal(Character cn, const char *cv, const char *ci);
void god_goto(int cn, int co, const char *cx, const char *cy);
void god_info(int cn, int co);
void god_who(int cn);
void god_top(int cn);
void god_create(int cn, int in);
void god_summon(int cn, char *spec1, char *spec2, char *spec3);
int god_thrall(int cn, char *spec1, char *spec2);
void god_mirror(int cn, char *spec1, char *spec2);
void god_tavern(int cn);
void god_build(int cn, int x);
void god_set_flag(int cn, int co, unsigned long long flag);
void god_erase(int cn, int co, int insist);
void god_raise_char(int cn, int co, int v);
void god_lower_char(int cn, int co, int v);
void god_donate_item(int in, int place);
void god_gold_char(int cn, int co, int v, char *silver);
void god_skill(int cn, int co, int n, int val);
int god_save(int cn, int co);
void god_luck(int cn, int co, int luck);
void user_who(int cn);
void god_set_purple(int cn, int co);
void god_iinfo(int cn, int in);
void god_tinfo(int cn, int temp);
void god_slap(int cn, int co);
void god_unique(int cn);
void god_reset_description(int cn, int co);
void god_set_name(int cn, int co, char *name);
void god_kick(int cn, int co);
void god_usurp(int cn, int co);
void god_grolm(int cn);
void god_gargoyle(int cn);
void god_grolm_info(int cn);
void god_grolm_start(int cn);
void god_racechange(int co, int temp);
void god_minor_racechange(int cn, int t);
char *int2str(int val);
void god_force(int cn, char *whom, char *text);
void do_enemy(int cn, char *npc, char *victim);
void god_exit_usurp(int cn);
void god_spritechange(int cn, int co, int sprite);
void god_add_ban(int cn, int co);
void god_del_ban(int cn, int nr);
void god_list_ban(int cn);
int god_change_pass(int cn, int co, char *pass);
void god_implist(int cn);
void god_set_gflag(int cn, int flag);
void god_shutup(int cn, int co);

#endif
