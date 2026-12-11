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

/* Borland <stdlib.h>: random(n) scales rand() rather than taking a modulo */
#define random(num) ((int)(((long long)rand() * (num)) / ((long long)RAND_MAX + 1)))
#define randomize() srand((unsigned)time(NULL))

/* Borland <fcntl.h> share flag; MSVCRT open() shares by default */
#define O_DENYNONE 0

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

/* Win16-era export keyword, meaningless for Win32 */
#define _export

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

#ifdef FUZZ_EXIT
/* the fuzz build (make fuzz-bin): exit() jumps back to the harness
   (tests/fuzz/fuzz_packets.cpp). Defined here, after the C++ library's
   headers, which have their own std::exit; compat.h comes first everywhere */
[[noreturn]] void fuzz_exit(int status);
#define exit fuzz_exit
#endif

#endif
