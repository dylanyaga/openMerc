/*
 * Helpers (helper.cpp): checked I/O, rank and class names, text helpers,
 * the lab transfers, the player analyser, the time and effect lists.
 */
#ifndef OPENMERC_HELPER_H
#define OPENMERC_HELPER_H

#include <sys/types.h>

ssize_t xread(int fd, void *buf, size_t len);
ssize_t xwrite(int fd, const void *buf, size_t len);
extern const char *rank_name[];
extern const char *who_rank_name[];
int create_special_item(int temp);
int killed_class(int cn, int val);
const char *get_class_name(int nr);
void titlecase_str(char *str);
int prefix(const char *name, const char *abbr);
char *ago_string(int dt);
int use_labtransfer(int cn, int nr, int exp_pts);
void use_labtransfer2(int cn, int co);
void player_analyser(int cn, char *text);
void show_time(int cn);
void effectlist(int cn);

#endif
