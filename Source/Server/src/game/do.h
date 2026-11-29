/*
 * Things players do by command (do.cpp): saying, shouting, seen, afk, ...
 */
#ifndef OPENMERC_DO_H
#define OPENMERC_DO_H

void do_say(int cn, char *text);
void do_shout(int cn, char *text);
int dbatoi(const char *text);
int dbatoi_self(int cn, const char *text);
void do_seen(int cn, char *cco);
void do_spellignore(int cn);
int isgroup(int cn, int co);
void do_afk(int cn, char *msg);

#endif
