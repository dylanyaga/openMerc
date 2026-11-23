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
#include <glob.h>
#endif

/* Borland <stdlib.h>: random(n) scales rand() rather than taking a modulo */
#define random(num) ((int)(((long long)rand() * (num)) / ((long long)RAND_MAX + 1)))
#define randomize() srand((unsigned)time(NULL))

/* Borland <fcntl.h> share flag; MSVCRT open() shares by default */
#define O_DENYNONE 0

/* Borland <stdlib.h> (and <windows.h>) provide max/min as macros */
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif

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

#ifdef _WIN32
/* Borland <dir.h>: findfirst/findnext (only used by the DOCONVERT sprite packer) */
#define FA_ARCH 0x20

struct ffblk {
    char ff_name[260];
    intptr_t ff_handle;
};

static inline int findnext(struct ffblk *ff)
{
    struct _finddata_t fd;

    if (_findnext(ff->ff_handle, &fd) != 0) {
        _findclose(ff->ff_handle);
        return -1;
    }
    strncpy(ff->ff_name, fd.name, sizeof(ff->ff_name) - 1);
    ff->ff_name[sizeof(ff->ff_name) - 1] = 0;
    return 0;
}

static inline int findfirst(const char *pattern, struct ffblk *ff, int attrib)
{
    struct _finddata_t fd;

    (void)attrib;
    ff->ff_handle = _findfirst(pattern, &fd);
    if (ff->ff_handle == -1) {
        return -1;
    }
    strncpy(ff->ff_name, fd.name, sizeof(ff->ff_name) - 1);
    ff->ff_name[sizeof(ff->ff_name) - 1] = 0;
    return 0;
}

#else /* POSIX */

/* Borland <dir.h>: findfirst/findnext (only used by the DOCONVERT sprite packer) */
#define FA_ARCH  0x20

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

struct ffblk {
    char ff_name[260];
    glob_t ff_glob;
    size_t ff_next;
};

static inline int findnext(struct ffblk *ff)
{
    if (ff->ff_next >= ff->ff_glob.gl_pathc) {
        globfree(&ff->ff_glob);
        return -1;
    }
    strncpy(ff->ff_name, ff->ff_glob.gl_pathv[ff->ff_next++], sizeof(ff->ff_name) - 1);
    ff->ff_name[sizeof(ff->ff_name) - 1] = 0;
    return 0;
}

static inline int findfirst(const char *pattern, struct ffblk *ff, int attrib)
{
    (void)attrib;
    ff->ff_next = 0;
    if (glob(pattern, 0, NULL, &ff->ff_glob)) {
        return -1;
    }
    return findnext(ff);
}

#endif /* _WIN32 */

#endif
