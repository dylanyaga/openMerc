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
#include <string>
#include <fcntl.h>
#include <strings.h>
#include <unistd.h>

#include "server.h"
#include "cli.h"
#include "world.h"

/* new login keys for the player <name>, in the character array as mapped
   (the World while serving, or char.dat mapped by the CLI command) */
int admin_reset_password(const char *name, std::string &msg)
{
	unsigned int keys[2];
	char buf[200];
	int cn;

	for (cn = 1; cn<MAXCHARS; cn++)
	{
		if (ch[cn].used && (ch[cn].flags & CF_PLAYER) && strcasecmp(ch[cn].name, name)==0)
		{
			break;
		}
	}
	if (cn==MAXCHARS)
	{
		msg = std::string("no player named ") + name;
		return(1);
	}

	/* the old tool used random() unseeded, so every reset produced the same keys */
	if (getentropy(keys, sizeof(keys)))
	{
		msg = std::string("getentropy: ") + strerror(errno);
		return(1);
	}
	ch[cn].pass1 = keys[0] & 0x7fffffff;    /* same range as random() */
	ch[cn].pass2 = keys[1] & 0x7fffffff;

	snprintf(buf, sizeof(buf), "Changed player %s (%d)'s password.", ch[cn].name, cn);
	msg = buf;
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

/* <number>: asks the server to reset (respawn) that NPC template;
   <text>: lists the templates whose name contains it. Works on the
   template and global arrays as mapped. */
int admin_respawn(const char *what, bool server_running, std::string &msg)
{
	char buf[200];
	int n, found = 0;

	msg.clear();
	if (!all_digits(what))
	{
		for (n = 0; n<MAXTCHARS; n++)
		{
			if (ch_temp[n].used && strstr(ch_temp[n].name, what))
			{
				snprintf(buf, sizeof(buf), "%s%d: %s (class %d)%s", found ? "\n" : "", n,
				         ch_temp[n].name, ch_temp[n].monster_class,
				         (ch_temp[n].flags & CF_RESPAWN) ? "" : " - does not respawn");
				msg += buf;
				found++;
			}
		}
		if (!found)
		{
			msg = std::string("no template name contains \"") + what + "\"";
			return(1);
		}
		return(0);
	}

	n = atoi(what);
	if (n<1 || n>=MAXTCHARS || !ch_temp[n].used)
	{
		msg = std::string("there is no template ") + what;
		return(1);
	}
	if (!(ch_temp[n].flags & CF_RESPAWN))
	{
		/* reset_char() would ignore it */
		snprintf(buf, sizeof(buf), "template %d (%s) does not respawn", n, ch_temp[n].name);
		msg = buf;
		return(1);
	}

	globs->reset_char = n;
	snprintf(buf, sizeof(buf), "Template %d (%s) will be reset%s.", n, ch_temp[n].name,
	         server_running ? "" : " when the server next runs");
	msg = buf;
	return(0);
}

/* merc-server reset-password: on char.dat directly (also while the server runs) */
int cmd_reset_password(const char *name)
{
	MappedFile<struct character> chars;
	std::string msg;
	int ret;

	if (!chars.map(DATDIR "/char.dat", MAXCHARS, nullptr, MappedRegion::Create::no))
	{
		return(1);
	}
	ch = chars.data();
	ret = admin_reset_password(name, msg);
	fprintf(ret ? stderr : stdout, "%s%s\n", ret ? "merc-server: " : "", msg.c_str());
	return(ret);
}

/* merc-server respawn: on tchar.dat / global.dat directly */
int cmd_respawn(const char *what)
{
	MappedFile<struct character> templates;
	MappedFile<struct global> globals;
	std::string msg;
	int ret;

	if (!templates.map(DATDIR "/tchar.dat", MAXTCHARS, nullptr, MappedRegion::Create::no) ||
	    !globals.map(DATDIR "/global.dat", 1, nullptr, MappedRegion::Create::no))
	{
		return(1);
	}
	ch_temp = templates.data();
	globs = globals.data();
	ret = admin_respawn(what, running_server_pid()!=0, msg);
	fprintf(ret ? stderr : stdout, "%s%s\n", ret ? "merc-server: " : "", msg.c_str());
	return(ret);
}
