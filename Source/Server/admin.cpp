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
#include <unistd.h>

#include "server.h"
#include "cli.h"
#include "world.h"

/* new login keys for a player: their client's login file stops working
   (use the god command #save <name> to export a new one) */
int cmd_reset_password(const char *name)
{
	MappedFile<struct character> chars;
	unsigned int keys[2];
	int cn;

	if (!chars.map(DATDIR "/char.dat", MAXCHARS, nullptr, MappedRegion::Create::no))
	{
		return(1);
	}
	ch = chars.data();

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
		return(1);
	}

	/* the old tool used random() unseeded, so every reset produced the same keys */
	if (getentropy(keys, sizeof(keys)))
	{
		perror("getentropy");
		return(1);
	}
	ch[cn].pass1 = keys[0] & 0x7fffffff;    /* same range as random() */
	ch[cn].pass2 = keys[1] & 0x7fffffff;

	printf("Changed player %s (%d)'s password.\n", ch[cn].name, cn);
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
	MappedFile<struct character> templates;
	MappedFile<struct global> globals;
	int n, found = 0;

	if (!templates.map(DATDIR "/tchar.dat", MAXTCHARS, nullptr, MappedRegion::Create::no))
	{
		return(1);
	}
	ch_temp = templates.data();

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
			return(1);
		}
		return(0);
	}

	n = atoi(what);
	if (n<1 || n>=MAXTCHARS || !ch_temp[n].used)
	{
		fprintf(stderr, "merc-server: there is no template %s\n", what);
		return(1);
	}
	else if (!(ch_temp[n].flags & CF_RESPAWN))
	{
		/* reset_char() would ignore it */
		fprintf(stderr, "merc-server: template %d (%s) does not respawn\n", n, ch_temp[n].name);
		return(1);
	}

	if (!globals.map(DATDIR "/global.dat", 1, nullptr, MappedRegion::Create::no))
	{
		return(1);
	}
	globals[0].reset_char = n;
	printf("Template %d will be reset%s.\n", n,
	       running_server_pid() ? "" : " when the server next runs");
	return(0);
}
