/*
 * Borland C++ 5.5 runtime compatibility for the MinGW-w64 (gcc) build.
 *
 * The client was written against Borland's RTL. This header maps the few
 * Borland-only functions and keywords it uses onto standard / MSVCRT ones,
 * keeping Borland's behaviour where it matters (e.g. random()).
 * Include it first in every client .c file.
 */
#ifndef OPENMERC_COMPAT_H
#define OPENMERC_COMPAT_H

/* The code uses the old DirectX SDK's named unions (ddpf.u1, ...).
   Must be defined before the first system header. */
#ifndef NONAMELESSUNION
#define NONAMELESSUNION
#endif

#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <time.h>
#include <io.h>
#include <direct.h>
#include <stdint.h>

/* Borland <stdlib.h>: random(n) scales rand() rather than taking a modulo */
#define random(num)  ((int)(((long long)rand() * (num)) / ((long long)RAND_MAX + 1)))
#define randomize()  srand((unsigned)time(NULL))

/* Borland <fcntl.h> share flag; MSVCRT open() shares by default */
#define O_DENYNONE 0

/* Borland <stdlib.h> (and <windows.h>) provide max/min as macros */
#ifndef max
#define max(a, b) (((a)>(b)) ? (a) : (b))
#endif
#ifndef min
#define min(a, b) (((a)<(b)) ? (a) : (b))
#endif

/* Win16-era export keyword, meaningless for Win32 */
#define _export

/* Borland <dir.h>: drive and directory helpers (drive 0 = A:) */
static inline int getdisk(void)
{
	return(_getdrive() - 1);
}

static inline int setdisk(int drive)
{
	_chdrive(drive + 1);
	return(26);
}

/* fills dir with the current directory of drive (0 = current, 1 = A:, ...)
   without the drive letter and leading backslash, as Borland's did */
static inline int getcurdir(int drive, char *dir)
{
	char buf[_MAX_PATH], *p = buf;

	if (!_getdcwd(drive, buf, sizeof(buf)))
	{
		return(-1);
	}
	if (p[0] && p[1]==':')
	{
		p += 2;
	}
	if (*p=='\\')
	{
		p++;
	}
	strcpy(dir, p);
	return(0);
}

/* Borland <dir.h>: findfirst/findnext (only used by the DOCONVERT sprite packer) */
#define FA_ARCH 0x20

struct ffblk
{
	char ff_name[260];
	intptr_t ff_handle;
};

static inline int findnext(struct ffblk *ff)
{
	struct _finddata_t fd;

	if (_findnext(ff->ff_handle, &fd)!=0)
	{
		_findclose(ff->ff_handle);
		return(-1);
	}
	strncpy(ff->ff_name, fd.name, sizeof(ff->ff_name) - 1);
	ff->ff_name[sizeof(ff->ff_name) - 1] = 0;
	return(0);
}

static inline int findfirst(const char *pattern, struct ffblk *ff, int attrib)
{
	struct _finddata_t fd;

	(void)attrib;
	ff->ff_handle = _findfirst(pattern, &fd);
	if (ff->ff_handle==-1)
	{
		return(-1);
	}
	strncpy(ff->ff_name, fd.name, sizeof(ff->ff_name) - 1);
	ff->ff_name[sizeof(ff->ff_name) - 1] = 0;
	return(0);
}

#endif
