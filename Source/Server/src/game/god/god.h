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
 * The god commands' work (god*.cpp in game/god/); the # commands themselves are
 * game/commands/commands.cpp's table.
 */
#ifndef OPENMERC_GOD_H
#define OPENMERC_GOD_H

#include <string>

class Character;
class Item;

/* #lookdepot, #lookinv, #lookequip: one kind of a character's items, listed to a god */
struct GodLook {
    /* the heading's start: "<title> : <name>" */
    const char *title;
    /* tells cn a line() per item of co's, returns how many */
    int (*list)(Character cn, Character co);
    void show(Character cn, const char *cv) const;
    static void line(Character cn, Item it);
};

extern const GodLook depot_look, inventory_look, equipment_look;

/* #raise, #lower: a god gives or takes experience points */
struct ExpChange {
    /* the answer to a negative amount */
    const char *negative_text;
    /* "Raised": the god's answer and the log line */
    const char *verb;
    /* what co is told, before the amount */
    const char *told;
    void (*change)(Character co, int v);
    void (*after)(Character co) = nullptr;
    void apply(Character cn, Character co, int v) const;
};

extern const ExpChange exp_raise, exp_lower;

/* false, with a word to cn, if co is nobody or past the characters */
bool target_ok(Character cn, Character co);
void god_steal(Character cn, const char *cv, const char *ci);
void god_goto(Character cn, Character co, const char *cx, const char *cy);
void god_info(Character cn, Character co);
void god_who(Character cn);
void god_create(Character cn, int number);
void god_summon(Character cn, char *spec1, char *spec2, char *spec3);
int god_thrall(Character cn, char *spec1, char *spec2);
void god_mirror(Character cn, char *spec1, char *spec2);
void god_tavern(Character cn);
void god_set_flag(Character cn, Character co, unsigned long long flag);
void god_erase(Character cn, Character co, int insist);
void god_donate_item(Item it, int place);
void god_gold_char(Character cn, Character co, int v, char *silver);
void god_skill(Character cn, Character co, int n, int val);
int god_save(Character cn, Character co);
void god_luck(Character cn, Character co, int luck);
void user_who(Character cn);
void god_set_purple(Character cn, Character co);
void god_iinfo(Character cn, Item in);
void god_tinfo(Character cn, int temp);
void god_slap(Character cn, Character co);
void god_unique(Character cn);
void god_reset_description(Character cn, Character co);
void god_set_name(Character cn, Character co, char *name);
void god_kick(Character cn, Character co);
void god_usurp(Character cn, Character co);
void god_grolm(Character cn);
void god_gargoyle(Character cn);
void god_grolm_info(Character cn);
void god_grolm_start(Character cn);
void god_racechange(Character co, int temp);
void god_minor_racechange(Character cn, int t);
/* a number short enough for a list: 98999, 99K, 99M */
std::string int2str(int val);
void god_force(Character cn, char *whom, char *text);
void do_enemy(Character cn, char *npc, char *victim);
void god_exit_usurp(Character cn);
/* name: a sprite in characters/, without the folder */
void god_spritechange(Character cn, Character co, const char *name);
int god_change_pass(Character cn, Character co, char *pass);
void god_implist(Character cn);
void god_set_gflag(Character cn, int flag);
void god_shutup(Character cn, Character co);

#endif
