/*
 * Helpers (helper.cpp): checked I/O, rank names, text helpers.
 */
#ifndef OPENMERC_HELPER_H
#define OPENMERC_HELPER_H

#include <sys/types.h>

ssize_t xread(int fd, void *buf, size_t len);
ssize_t xwrite(int fd, const void *buf, size_t len);
extern const char *rank_name[];
extern const char *who_rank_name[];
void titlecase_str(char *str);
int prefix(const char *abbr, const char *name);
char *ago_string(int dt);

#endif
