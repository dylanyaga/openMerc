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
 * Helpers (helper.cpp): checked I/O, rank names, text helpers.
 */
#ifndef OPENMERC_HELPER_H
#define OPENMERC_HELPER_H

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/types.h>

ssize_t xwrite(int fd, const void *buf, size_t len);
extern const char *who_rank_name[];
void titlecase_str(char *str);
int prefix(const char *abbr, const char *name);
/* a number and nothing else; an empty text is none */
bool all_digits(const char *s);
/* how long ago that many ticks are: "just now", "5 minutes ago", ... "3 months ago" */
std::string ago(int ticks);
/* "1st", "2nd", "11th", "21st" */
std::string ordinal(int n);

/* a text that is no format, only a line with places in it: its first "%s" becomes the first value, the next one the next,
   any more the last; everything else, other percent signs too, stays as it is written */
std::string filled(const char *line, std::initializer_list<const char *> values);

/* text into a fixed char array (a record's name, reference, description,
   text[n]), cut to fit: copy_text is strcpy, format_text is sprintf,
   bounded by the array's size. Bytes after the end are left as they are,
   as strcpy and sprintf leave them. */
template <size_t N> void copy_text(char (&dst)[N], const char *src)
{
    size_t len = strnlen(src, N - 1);

    memmove(dst, src, len); /* (strcpy: the same bytes when it fits) */
    dst[len] = 0;
}
template <size_t N> __attribute__((format(printf, 2, 3))) void format_text(char (&dst)[N], const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    vsnprintf(dst, N, fmt, args);
    va_end(args);
}

#endif
