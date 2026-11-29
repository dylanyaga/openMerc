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
const char *get_class_name(int nr);
void titlecase_str(char *str);
int prefix(const char *name, const char *abbr);
char *ago_string(int dt);

#endif
