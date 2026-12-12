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
 * Borland C++ 5.5 runtime compatibility for the gcc builds (MinGW-w64 and
 * native Linux).
 *
 * The client was written against Borland's RTL. This header maps the few
 * Borland-only functions and keywords it uses onto standard / MSVCRT ones,
 * keeping Borland's behaviour where it matters (e.g. random()).
 * Include it first in every client .c file.
 */
#ifndef OPENMERC_COMPAT_H
#define OPENMERC_COMPAT_H

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#ifdef _WIN32
#include <malloc.h>
#include <io.h>
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#endif

/* Borland's random(n), kept on purpose (a legacy quirk): it scales rand() into
   0..n-1 rather than taking a modulo, so the old client's random choices
   (the setup screen's race pick, the sprite cache's ticker) fall the same way */
static inline int borland_random(int num)
{
    return (int)(((long long)rand() * num) / ((long long)RAND_MAX + 1));
}

/* Borland's <stdlib.h> max/min macros, as functions (like the server's
   gendefs.h): each argument is evaluated once (no call relied on the macros'
   double evaluation). Both values are compared and returned in the type C's
   ?: gave them (int and unsigned compare as unsigned), as the macros did.
   Arguments by value, so packed fields can be passed. */
template <typename A, typename B> constexpr auto max(A a, B b)
{
    using T = decltype(a > b ? a : b);
    return (T)a > (T)b ? (T)a : (T)b;
}
template <typename A, typename B> constexpr auto min(A a, B b)
{
    using T = decltype(a < b ? a : b);
    return (T)a < (T)b ? (T)a : (T)b;
}

/* read()/write() the whole length (looping over short transfers): 1 = done,
   0 = error or end of file. The client used to ignore what they returned. */
static inline int read_all(int fd, void *buf, size_t len)
{
    char *p = (char *)buf;

    while (len > 0) {
        int n = read(fd, p, (unsigned)min(len, (size_t)1 << 30));
        if (n <= 0) {
            return 0;
        }
        p += n;
        len -= n;
    }
    return 1;
}

static inline int write_all(int fd, const void *buf, size_t len)
{
    const char *p = (const char *)buf;

    while (len > 0) {
        int n = write(fd, p, (unsigned)min(len, (size_t)1 << 30));
        if (n <= 0) {
            return 0;
        }
        p += n;
        len -= n;
    }
    return 1;
}

#ifndef _WIN32 /* POSIX */

/* MSVCRT/Borland open() flag; POSIX has no text mode */
#define O_BINARY 0

/* Borland <io.h>: length of an open file */
static inline long filelength(int handle)
{
    struct stat st;

    if (fstat(handle, &st)) {
        return -1;
    }
    return (long)st.st_size;
}

#endif /* !_WIN32 */

#endif
