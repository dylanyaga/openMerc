/*
 * merc-server reset-password / respawn: small jobs on the data files that
 * also work while the server runs (the files are shared mmaps, so the
 * server sees the change at once). They replace the old `password` and
 * `respawn` programs.
 */
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "server.h"
#include "cli.h"

/* maps one existing data file; never creates or resizes it (unlike load()) */
static void *map_file(const char *file, size_t size)
{
	struct stat st;
	void *p;
	int fd = open(file, O_RDWR);

	if (fd==-1)
	{
		fprintf(stderr, "merc-server: %s: %s\n", file, strerror(errno));
		return(nullptr);
	}
	if (fstat(fd, &st) || (size_t)st.st_size<size)
	{
		fprintf(stderr, "merc-server: %s is too small (%lld bytes, need %zu)\n",
		        file, (long long)st.st_size, size);
		close(fd);
		return(nullptr);
	}
	p = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (p==MAP_FAILED)
	{
		fprintf(stderr, "merc-server: cannot map %s: %s\n", file, strerror(errno));
		return(nullptr);
	}
	return(p);
}

/* new login keys for a player: their client's login file stops working
   (use the god command #save <name> to export a new one) */
int cmd_reset_password(const char *name)
{
	unsigned int keys[2];
	int cn;

	ch = (struct character *)map_file(DATDIR "/char.dat", CHARSIZE);
	if (!ch)
	{
		return(1);
	}

	for (cn = 1; cn<MAXCHARS; cn++)
	{
		if (ch[cn].used && (ch[cn].flags & CF_PLAYER) && strcasecmp(ch[cn].name, name)==0)
		{
			break;
		}
	}
	if (cn==MAXCHARS)
	{
		fprintf(stderr, "merc-server: no player named %s\n", name);
		munmap(ch, CHARSIZE);
		return(1);
	}

	/* the old tool used random() unseeded, so every reset produced the same keys */
	if (getentropy(keys, sizeof(keys)))
	{
		perror("getentropy");
		munmap(ch, CHARSIZE);
		return(1);
	}
	ch[cn].pass1 = keys[0] & 0x7fffffff;    /* same range as random() */
	ch[cn].pass2 = keys[1] & 0x7fffffff;

	printf("Changed player %s (%d)'s password.\n", ch[cn].name, cn);
	munmap(ch, CHARSIZE);
	return(0);
}

static bool all_digits(const char *s)
{
	if (!*s)
	{
		return(false);
	}
	for (; *s; s++)
	{
		if (!isdigit((unsigned char)*s))
		{
			return(false);
		}
	}
	return(true);
}

/* <number>: asks the running server to reset (respawn) that NPC template;
   <text>: lists the templates whose name contains it */
int cmd_respawn(const char *what)
{
	int n, found = 0, ret = 0;

	ch_temp = (struct character *)map_file(DATDIR "/tchar.dat", TCHARSIZE);
	if (!ch_temp)
	{
		return(1);
	}

	if (!all_digits(what))
	{
		for (n = 0; n<MAXTCHARS; n++)
		{
			if (ch_temp[n].used && strstr(ch_temp[n].name, what))
			{
				printf("%d: %s (class %d)%s\n", n, ch_temp[n].name, ch_temp[n].monster_class,
				       (ch_temp[n].flags & CF_RESPAWN) ? "" : " - does not respawn");
				found++;
			}
		}
		if (!found)
		{
			fprintf(stderr, "merc-server: no template name contains \"%s\"\n", what);
			ret = 1;
		}
		munmap(ch_temp, TCHARSIZE);
		return(ret);
	}

	n = atoi(what);
	if (n<1 || n>=MAXTCHARS || !ch_temp[n].used)
	{
		fprintf(stderr, "merc-server: there is no template %s\n", what);
		ret = 1;
	}
	else if (!(ch_temp[n].flags & CF_RESPAWN))
	{
		/* reset_char() would ignore it */
		fprintf(stderr, "merc-server: template %d (%s) does not respawn\n", n, ch_temp[n].name);
		ret = 1;
	}
	munmap(ch_temp, TCHARSIZE);
	if (ret)
	{
		return(ret);
	}

	globs = (struct global *)map_file(DATDIR "/global.dat", sizeof(struct global));
	if (!globs)
	{
		return(1);
	}
	globs->reset_char = n;
	munmap(globs, sizeof(struct global));
	printf("Template %d will be reset%s.\n", n,
	       running_server_pid() ? "" : " when the server next runs");
	return(0);
}
