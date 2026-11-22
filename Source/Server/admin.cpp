/*
 * merc-server reset-password / respawn: small jobs on the data files that
 * also work while the server runs (the files are shared mmaps, so the
 * server sees the change at once). They replace the old `password` and
 * `respawn` programs.
 */
#include <cctype>
#include <filesystem>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <fcntl.h>
#include <strings.h>
#include <termios.h>
#include <unistd.h>

#include "server.h"
#include "cli.h"
#include "world.h"
#include "config.h"
#include "db.h"
#include "db_schema.h"
#include "world_db.h"
#include "web_api.h"
#include "admin_users.h"
#include "bans.h"
#include "storage.h"

/* new login keys for the player <name>, in the character array as mapped
   (the World while serving, or char.dat mapped by the CLI command) */
int admin_reset_password(const char *name, std::string &msg)
{
	unsigned int keys[2];
	char buf[200];
	int cn;

	for (cn = 1; cn<MAXCHARS; cn++)
	{
		if (world.chars[cn].used && (world.chars[cn].flags & CF_PLAYER) && strcasecmp(world.chars[cn].name, name)==0)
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
	world.chars[cn].pass1 = keys[0] & 0x7fffffff;    /* same range as random() */
	world.chars[cn].pass2 = keys[1] & 0x7fffffff;

	snprintf(buf, sizeof(buf), "Changed player %s (%d)'s password.", world.chars[cn].name, cn);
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
			if (world.char_templates[n].used && strstr(world.char_templates[n].name, what))
			{
				snprintf(buf, sizeof(buf), "%s%d: %s (class %d)%s", found ? "\n" : "", n,
				         world.char_templates[n].name, world.char_templates[n].monster_class,
				         (world.char_templates[n].flags & CF_RESPAWN) ? "" : " - does not respawn");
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
	if (n<1 || n>=MAXTCHARS || !world.char_templates[n].used)
	{
		msg = std::string("there is no template ") + what;
		return(1);
	}
	if (!(world.char_templates[n].flags & CF_RESPAWN))
	{
		/* reset_char() would ignore it */
		snprintf(buf, sizeof(buf), "template %d (%s) does not respawn", n, world.char_templates[n].name);
		msg = buf;
		return(1);
	}

	world.globals->reset_char = n;
	snprintf(buf, sizeof(buf), "Template %d (%s) will be reset%s.", n, world.char_templates[n].name,
	         server_running ? "" : " when the server next runs");
	msg = buf;
	return(0);
}

/* merc-server reset-password: on char.dat directly (also while the server runs) */
int cmd_reset_password(const char *name)
{
	std::string msg;
	int ret;

	if (!world.chars.map(DATDIR "/char.dat", MAXCHARS, nullptr, MappedRegion::Create::no))
	{
		return(1);
	}
	ret = admin_reset_password(name, msg);
	fprintf(ret ? stderr : stdout, "%s%s\n", ret ? "merc-server: " : "", msg.c_str());
	return(ret);
}

/* merc-server respawn: on tchar.dat / global.dat directly */
int cmd_respawn(const char *what)
{
	std::string msg;
	int ret;

	if (!world.char_templates.map(DATDIR "/tchar.dat", MAXTCHARS, nullptr, MappedRegion::Create::no) ||
	    !world.globals.map(DATDIR "/global.dat", 1, nullptr, MappedRegion::Create::no))
	{
		return(1);
	}
	ret = admin_respawn(what, running_server_pid()!=0, msg);
	fprintf(ret ? stderr : stdout, "%s%s\n", ret ? "merc-server: " : "", msg.c_str());
	return(ret);
}

/* merc-server init <dir> [--from <dir>]: a new world from a snapshot (the
   .dat files, badnames/badwords, server.conf.example), by default the one
   next to the merc-server binary */
int cmd_init(const char *dest, const char *from)
{
	namespace fs = std::filesystem;
	static const char *const files[] = {
		"map.dat", "char.dat", "tchar.dat", "item.dat", "titem.dat", "effect.dat", "global.dat",
	};
	std::error_code ec;
	fs::path src, dst = dest;

	if (from)
	{
		src = from;
	}
	else
	{
		src = fs::read_symlink("/proc/self/exe", ec).parent_path();
	}
	for (const char *f : files)
	{
		if (!fs::is_regular_file(src / DATDIR / f, ec))
		{
			fprintf(stderr, "merc-server: no world snapshot in %s (missing %s/%s); use --from <dir>\n",
			        src.c_str(), DATDIR, f);
			return(1);
		}
	}
	if (fs::exists(dst / DATDIR / "char.dat", ec))
	{
		fprintf(stderr, "merc-server: %s already holds a world; not touching it\n", dst.c_str());
		return(1);
	}
	for (const char *d : { DATDIR, ".save", ".tmp" })
	{
		fs::create_directories(dst / d, ec);
		if (ec)
		{
			fprintf(stderr, "merc-server: cannot create %s: %s\n", (dst / d).c_str(), ec.message().c_str());
			return(1);
		}
	}
	printf("Creating a world in %s from %s\n", dst.c_str(), src.c_str());
	for (const char *f : files)
	{
		if (!fs::copy_file(src / DATDIR / f, dst / DATDIR / f, ec))
		{
			fprintf(stderr, "merc-server: copying %s: %s\n", f, ec.message().c_str());
			return(1);
		}
		fs::permissions(dst / DATDIR / f, fs::perms::owner_read | fs::perms::owner_write, ec);
	}
	for (const char *f : { "badnames.txt", "badwords.txt", "server.conf.example" })
	{
		if (fs::is_regular_file(src / f, ec))
		{
			fs::copy_file(src / f, dst / f, fs::copy_options::overwrite_existing, ec);
		}
	}
	if (!fs::exists(dst / "server.conf", ec) && fs::is_regular_file(dst / "server.conf.example", ec))
	{
		fs::copy_file(dst / "server.conf.example", dst / "server.conf", ec);
		fs::permissions(dst / "server.conf", fs::perms::owner_read | fs::perms::owner_write, ec);
	}
	printf("Done. Start it with: merc-server --data-dir %s serve\n", dst.c_str());
	return(0);
}

/* opens world.db (creating it) and brings it up to date */
static bool open_db(Db &db, std::string &msg)
{
	config_load_quiet();
	if (!db.open(db_file(), true))
	{
		msg = db.error();
		return(false);
	}
	return(db_migrate(db, msg));
}

/* merc-server migrate */
int cmd_migrate(void)
{
	Db db;
	std::string msg;

	if (!open_db(db, msg))
	{
		fprintf(stderr, "merc-server: %s\n", msg.c_str());
		return(1);
	}
	printf("%s\n", msg.c_str());
	return(0);
}

/* what the world holds: "N characters (M players), N items, N effects" */
static std::string world_counts(void)
{
	int chars = 0, players = 0, items = 0, effects = 0;

	for (int n = 1; n<MAXCHARS; n++)
	{
		if (world.chars[n].used!=USE_EMPTY)
		{
			chars++;
			players += (world.chars[n].flags & CF_PLAYER) && !(world.chars[n].flags & CF_BODY);
		}
	}
	for (int n = 1; n<MAXITEM; n++)
	{
		items += world.items[n].used!=USE_EMPTY;
	}
	for (int n = 1; n<MAXEFFECT; n++)
	{
		effects += world.effects[n].used!=USE_EMPTY;
	}
	return(std::to_string(chars) + " characters (" + std::to_string(players) + " players), " +
	       std::to_string(items) + " items, " + std::to_string(effects) + " effects, " +
	       std::to_string(maxban) + " ban list places");
}

/* merc-server import-dat / export-dat: the seven .dat files mapped into
   the World (and banlist.dat), the whole world copied one way or the other */
int cmd_players_dat(bool import)
{
	Db db;
	std::string msg;
	bool ok;

	if (!open_db(db, msg))
	{
		fprintf(stderr, "merc-server: %s\n", msg.c_str());
		return(1);
	}
	if (!world.chars.map(DATDIR "/char.dat", MAXCHARS, nullptr, MappedRegion::Create::no) ||
	    !world.items.map(DATDIR "/item.dat", MAXITEM, nullptr, MappedRegion::Create::no) ||
	    !world.effects.map(DATDIR "/effect.dat", MAXEFFECT, nullptr, MappedRegion::Create::no) ||
	    !world.globals.map(DATDIR "/global.dat", 1, nullptr, MappedRegion::Create::no) ||
	    !world.char_templates.map(DATDIR "/tchar.dat", MAXTCHARS, nullptr, MappedRegion::Create::no) ||
	    !world.item_templates.map(DATDIR "/titem.dat", MAXTITEM, nullptr, MappedRegion::Create::no) ||
	    !world.map.map(DATDIR "/map.dat", (size_t)MAPX * MAPY, nullptr, MappedRegion::Create::no))
	{
		return(1);
	}
	WorldTables tables = world_tables();

	if (import)
	{
		god_read_banlist();     /* none = no bans */
		ok = world_db_save_all(db, tables, msg);
		if (ok)
		{
			msg = "stored in " + db.path() + ": " + world_counts() + ", the templates, the map and the globals";
		}
	}
	else
	{
		ok = world_db_load(db, tables, msg);
		if (ok)
		{
			ok = god_write_banlist()!=0;
			msg = ok ? "loaded from " + db.path() + " into .dat: " + world_counts() + " (" + msg + "); banlist.dat written"
			         : "writing banlist.dat failed";
		}
		for (const MappedRegion *f : { (MappedRegion *)&world.chars, (MappedRegion *)&world.items,
		                               (MappedRegion *)&world.effects, (MappedRegion *)&world.globals,
		                               (MappedRegion *)&world.char_templates, (MappedRegion *)&world.item_templates,
		                               (MappedRegion *)&world.map })
		{
			f->sync(true);
		}
	}
	fprintf(ok ? stdout : stderr, "%s%s\n", ok ? "" : "merc-server: ", msg.c_str());
	return(ok ? 0 : 1);
}

/* merc-server api <path>[?key=value&...] */
int cmd_api(const char *path)
{
	std::string p = path, what = p.substr(0, p.find('?'));
	std::map<std::string, std::string> params;

	if (p.find('?')!=std::string::npos)
	{
		std::string q = p.substr(p.find('?') + 1);
		size_t at = 0;

		while (at<=q.size())
		{
			size_t amp = q.find('&', at), eq;
			std::string kv = q.substr(at, amp==std::string::npos ? std::string::npos : amp - at);

			if ((eq = kv.find('='))!=std::string::npos)
			{
				params[kv.substr(0, eq)] = kv.substr(eq + 1);
			}
			if (amp==std::string::npos)
			{
				break;
			}
			at = amp + 1;
		}
	}
	config_load_quiet();
	if (!storage_select() || !storage().open())
	{
		fprintf(stderr, "merc-server: cannot open the world\n");
		return(1);
	}
	ApiReply r = web_api(what, params);
	storage().close();
	printf("%s\n", r.json.c_str());
	return(r.status==200 ? 0 : 1);
}

/* a password: typed twice on the terminal without echo, or one line from
   stdin when that isn't a terminal (scripts) */
static bool read_password(std::string &out)
{
	auto line = [](FILE *f, std::string &s) {
		char buf[256];

		if (!fgets(buf, sizeof(buf), f))
		{
			return(false);
		}
		s = buf;
		while (!s.empty() && (s.back()=='\n' || s.back()=='\r'))
		{
			s.pop_back();
		}
		return(true);
	};

	if (!isatty(0))
	{
		return(line(stdin, out));
	}
	struct termios old, quiet;
	std::string again;

	tcgetattr(0, &old);
	quiet = old;
	quiet.c_lflag &= ~(tcflag_t)ECHO;
	tcsetattr(0, TCSAFLUSH, &quiet);
	fprintf(stderr, "Password: ");
	bool ok = line(stdin, out);
	fprintf(stderr, "\nAgain: ");
	ok = ok && line(stdin, again);
	fprintf(stderr, "\n");
	tcsetattr(0, TCSAFLUSH, &old);
	if (ok && out!=again)
	{
		fprintf(stderr, "merc-server: the two passwords differ\n");
		return(false);
	}
	return(ok);
}

/* merc-server admin-user ... */
int cmd_admin_user(const std::vector<std::string> &args)
{
	Db db;
	std::string msg, err, password;
	const std::string what = args.size()>1 ? args[1] : "list";
	auto need = [&](size_t n) {
		if (args.size()!=n)
		{
			fprintf(stderr, "merc-server: usage: admin-user list | add <name> <role> | passwd <name> | role <name> <role> | remove <name>\n");
			return(false);
		}
		return(true);
	};

	if (!open_db(db, msg))
	{
		fprintf(stderr, "merc-server: %s\n", msg.c_str());
		return(1);
	}
	if (what=="list" && need(2))
	{
		std::vector<AdminUser> all = admin_user_list(db);

		if (all.empty())
		{
			printf("No admin accounts yet (merc-server admin-user add <name> admin).\n");
		}
		for (const AdminUser &u : all)
		{
			printf("%-20s %-10s created %s, last login %s\n", u.name.c_str(), u.role.c_str(), u.created.c_str(),
			       u.last_login.empty() ? "never" : u.last_login.c_str());
		}
		return(0);
	}
	bool ok;
	if (what=="add" && need(4))
	{
		ok = read_password(password) && admin_user_add(db, args[2], args[3], password, err);
		msg = "Account " + args[2] + " (" + args[3] + ") added.";
	}
	else if (what=="passwd" && need(3))
	{
		ok = read_password(password) && admin_user_password(db, args[2], password, err);
		msg = "Password of " + args[2] + " changed.";
	}
	else if (what=="role" && need(4))
	{
		ok = admin_user_role(db, args[2], args[3], err);
		msg = args[2] + " is now " + args[3] + ".";
	}
	else if (what=="remove" && need(3))
	{
		ok = admin_user_remove(db, args[2], err);
		msg = "Account " + args[2] + " removed.";
	}
	else
	{
		if (what!="list" && what!="add" && what!="passwd" && what!="role" && what!="remove")
		{
			need(0);
		}
		return(2);
	}
	if (!ok)
	{
		if (!err.empty())
		{
			fprintf(stderr, "merc-server: %s\n", err.c_str());
		}
		return(1);
	}
	audit_write(db, "(console)", "admin-user " + what, args[2], "", what=="role" ? args[3] : "");
	printf("%s\n", msg.c_str());
	return(0);
}
