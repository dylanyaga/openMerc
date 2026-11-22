/*
 * Server console (see console.h). stdin is polled without blocking between
 * ticks; complete lines are run as commands at that safe point, so they see
 * and change the world like the game code does. If stdin is not readable
 * (closed, /dev/null, a service manager) the console switches itself off.
 *
 * Command output goes to the terminal only; anything that changes the
 * world or a player is also written to the log.
 */
#include <cctype>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <poll.h>
#include <string>
#include <strings.h>
#include <unistd.h>

#include "server.h"
#include "cli.h"
#include "console.h"
#include "checkpoint.h"
#include "world.h"
#include "logfile.h"
#include "config.h"

extern volatile int quit;

static bool enabled = false;
static std::string pending;         /* typed, not yet a full line */
static time_t started;
static bool following = false;     /* log follow: the live log is shown until Enter */

/* a shutdown with a countdown (shutdown <minutes> [reason]) */
static time_t shutdown_at = 0;      /* 0 = none planned */
static std::string shutdown_reason;
static long shutdown_next = 0;      /* next warning at this many seconds left */

/* the warnings players get: every minute, then 30 and 10 seconds before */
static long next_warning_below(long left)
{
	if (left>60)
	{
		return(((left - 1) / 60) * 60);
	}
	if (left>30)
	{
		return(30);
	}
	if (left>10)
	{
		return(10);
	}
	return(0);
}

static void announce_shutdown(long left)
{
	char when[64];

	if (left>=60)
	{
		snprintf(when, sizeof(when), "%ld minute%s", left / 60, left>=120 ? "s" : "");
	}
	else
	{
		snprintf(when, sizeof(when), "%ld seconds", left);
	}
	do_announce(0, 0, "The server shuts down in %s%s%s\n", when,
	            shutdown_reason.empty() ? "." : ": ", shutdown_reason.c_str());
	xlog("Console: shutdown in %s%s%s", when, shutdown_reason.empty() ? "" : ": ", shutdown_reason.c_str());
}

/* once per game loop pass: warnings, then the shutdown itself */
static void shutdown_countdown(void)
{
	long left;

	if (!shutdown_at || quit)
	{
		return;
	}
	left = (long)(shutdown_at - time(NULL));
	if (left<=0)
	{
		shutdown_at = 0;
		do_announce(0, 0, "The server is shutting down now.\n");
		xlog("Console: planned shutdown");
		quit = 1;
		return;
	}
	if (left<=shutdown_next)
	{
		announce_shutdown(shutdown_next);
		shutdown_next = next_warning_below(shutdown_next);
	}
}

static void out(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void out(const char *format, ...)
{
	va_list args;
	char buf[2048];

	va_start(args, format);
	vsnprintf(buf, sizeof(buf), format, args);
	va_end(args);
	log_terminal_line(buf);
}

/* an online player by exact or unique-prefix name (like the god commands) */
static int find_player(const char *name)
{
	int co = do_lookup_char(name);

	if (!co || !IS_SANEPLAYER(co))
	{
		out("No player named %s.", name);
		return(0);
	}
	return(co);
}

static void cmd_help(const char *)
{
	out("Console commands:");
	out("  log [lines]                the last lines of the log (default 20)");
	out("  log follow                 show the live log until Enter");
	out("  who                        players online");
	out("  stats                      uptime, players, traffic");
	out("  say <text>                 announce <text> to everyone online");
	out("  kick <player>              log a player out");
	out("  reset-password <player>    new login keys (their login file stops working)");
	out("  respawn <number|name>      reset an NPC template now / list templates");
	out("  info <player|number>       a character's details");
	out("  find <name>                characters and templates whose name contains it");
	out("  ban <player|a.b.c.d>       ban a player's networks (and kick) / an address's class C net");
	out("  unban <number> / bans      remove a ban / list the bans");
	out("  config reload              re-read server.conf");
	out("  save                       write the data files to disk now and take a checkpoint");
	out("  shutdown [now]             shut down cleanly now (like Ctrl+C)");
	out("  shutdown <min> [reason]    shut down in <min> minutes, warning the players");
	out("  shutdown cancel            cancel a planned shutdown");
}

static void cmd_who(const char *)
{
	int n, cn, count = 0;
	unsigned int a;

	for (n = 1; n<MAXPLAYER; n++)
	{
		if (!player[n].sock)
		{
			continue;
		}
		cn = player[n].usnr;
		a = player[n].addr;
		if (cn>0 && cn<MAXCHARS && ch[cn].player==n)
		{
			out("  %-20s cn %-5d at %4d,%-4d from %u.%u.%u.%u%s", ch[cn].name, cn, ch[cn].x, ch[cn].y,
			    a & 255, (a >> 8) & 255, (a >> 16) & 255, a >> 24,
			    (ch[cn].flags & (CF_GOD | CF_IMP)) ? " (staff)" : "");
		}
		else
		{
			out("  %-20s from %u.%u.%u.%u", "(logging in)", a & 255, (a >> 8) & 255, (a >> 16) & 255, a >> 24);
		}
		count++;
	}
	out("%d connection(s).", count);
}

static void cmd_stats(const char *)
{
	long up = (long)(time(NULL) - started);
	int n, cn, online = 0;

	for (n = 1; n<MAXPLAYER; n++)
	{
		cn = player[n].usnr;
		if (player[n].sock && cn>0 && cn<MAXCHARS && ch[cn].player==n && ch[cn].used==USE_ACTIVE)
		{
			online++;
		}
	}
	out("Up %ldd %02ld:%02ld:%02ld (this run), tick %d, %d player(s) online (most ever %d).",
	    up / 86400, (up / 3600) % 24, (up / 60) % 60, up % 60,
	    globs->ticker, online, globs->max_online);
	out("Traffic: %.1f MB sent, %.1f MB received.", globs->send / 1048576.0, globs->recv / 1048576.0);
	if (shutdown_at)
	{
		long left = (long)(shutdown_at - time(NULL));

		out("Shutdown planned in %ldm %02lds%s%s.", left / 60, left % 60,
		    shutdown_reason.empty() ? "" : ": ", shutdown_reason.c_str());
	}
}

static void cmd_say(const char *text)
{
	if (!*text)
	{
		out("Usage: say <text>");
		return;
	}
	do_announce(0, 0, "Server: %s\n", text);
	xlog("Console: announced \"%s\"", text);
}

static void cmd_kick(const char *name)
{
	int co;

	if (!*name)
	{
		out("Usage: kick <player>");
		return;
	}
	if (!(co = find_player(name)))
	{
		return;
	}
	if (ch[co].used!=USE_ACTIVE || !ch[co].player)
	{
		out("%s is not online.", ch[co].name);
		return;
	}
	plr_logout(co, ch[co].player, LO_IDLE);    /* like the god command #kick */
	ch[co].flags |= CF_KICKED;
	xlog("Console: kicked %s (%d)", ch[co].name, co);
	out("Kicked %s.", ch[co].name);
}

static void cmd_reset_password_live(const char *name)
{
	std::string msg;

	if (!*name)
	{
		out("Usage: reset-password <player>");
		return;
	}
	if (admin_reset_password(name, msg)==0)
	{
		xlog("Console: %s", msg.c_str());
	}
	out("%s", msg.c_str());
}

static void cmd_respawn_live(const char *what)
{
	std::string msg;

	if (!*what)
	{
		out("Usage: respawn <template-number|name>");
		return;
	}
	if (admin_respawn(what, true, msg)==0 && strchr(msg.c_str(), '\n')==nullptr && strstr(msg.c_str(), "will be reset"))
	{
		xlog("Console: %s", msg.c_str());
	}
	out("%s", msg.c_str());
}

static void cmd_log(const char *args)
{
	int n;

	if (strcasecmp(args, "follow")==0 || strcasecmp(args, "f")==0)
	{
		out("Following the log; press Enter to stop.");
		following = true;
		log_set_echo(LogEcho::all);
		return;
	}
	n = *args ? atoi(args) : 20;

	if (n<1 || n>5000)
	{
		out("Usage: log [lines]   (1-5000, default 20), or: log follow");
		return;
	}
	for (const std::string &l : log_tail(n))
	{
		out("%s", l.c_str());
	}
}

/* a character by name (players first, like the god commands) or number */
static int find_char(const char *what)
{
	int co;

	if (isdigit((unsigned char)*what))
	{
		co = atoi(what);
		if (!IS_SANECHAR(co) || ch[co].used==USE_EMPTY)
		{
			out("No character %s.", what);
			return(0);
		}
		return(co);
	}
	if (!(co = do_lookup_char(what)))
	{
		out("No character named %s.", what);
	}
	return(co);
}

static void cmd_info(const char *what)
{
	int co, pts;
	unsigned int t;
	const char *state;

	if (!*what)
	{
		out("Usage: info <player|character number>");
		return;
	}
	if (!(co = find_char(what)))
	{
		return;
	}
	pts = ch[co].points_tot;
	state = (ch[co].flags & CF_BODY) ? "a body" : ch[co].used==USE_ACTIVE ? (ch[co].player ? "online" : "active") : "offline";
	if (IS_PLAYER(co))
	{
		out("%s %s (%d), player, %s. Exp %s, %s to the next rank.", who_rank_name[points2rank(pts)], ch[co].name, co,
		    state, int2str(pts), int2str(points_tolevel(pts)));
	}
	else
	{
		out("%s %s (%d), NPC from template %d, %s.", who_rank_name[points2rank(pts)], ch[co].name, co,
		    ch[co].temp, state);
	}
	out("  Pos %d,%d. HP %d/%d, End %d/%d, Mana %d/%d.", ch[co].x, ch[co].y,
	    ch[co].a_hp / 1000, ch[co].hp[5], ch[co].a_end / 1000, ch[co].end[5], ch[co].a_mana / 1000, ch[co].mana[5]);
	out("  Gold %d.%02dG, bank %d.%02dG. Armor %d, weapon %d, alignment %d.",
	    ch[co].gold / 100, ch[co].gold % 100, ch[co].data[CHD_BANK] / 100, ch[co].data[CHD_BANK] % 100,
	    ch[co].armor, ch[co].weapon, ch[co].alignment);
	if (IS_PLAYER(co))
	{
		t = ch[co].total_online_time;
		out("  Deaths %d, saved by the gods %d. Online %ud %uh %um in all%s.", ch[co].data[CHD_DEATHS],
		    ch[co].data[CHD_SAVED], t / (TICKS * 86400), t / (TICKS * 3600) % 24, t / (TICKS * 60) % 60,
		    (ch[co].flags & CF_GOD) ? "; god" : (ch[co].flags & CF_IMP) ? "; imp" : "");
		out("  Kills: %d below / %d at / %d above own rank; %d players, %d shopkeepers.",
		    ch[co].data[CHD_KILLS_BELOW], ch[co].data[CHD_KILLS_AT], ch[co].data[CHD_KILLS_ABOVE],
		    ch[co].data[CHD_PLAYERKILLS], ch[co].data[CHD_SHOPKILLS]);
	}
}

/* characters and templates whose name contains <text> */
static void cmd_find(const char *text)
{
	int n, found = 0;

	if (strlen(text)<2)
	{
		out("Usage: find <at least 2 letters of a name>");
		return;
	}
	for (n = 1; n<MAXCHARS && found<30; n++)
	{
		if (ch[n].used!=USE_EMPTY && !(ch[n].flags & CF_BODY) && strcasestr(ch[n].name, text))
		{
			out("  char %5d  %-20s %s%s at %d,%d", n, ch[n].name, IS_PLAYER(n) ? "player" : "NPC",
			    ch[n].used==USE_ACTIVE && ch[n].player ? " (online)" : "", ch[n].x, ch[n].y);
			found++;
		}
	}
	for (n = 1; n<MAXTCHARS && found<30; n++)
	{
		if (ch_temp[n].used!=USE_EMPTY && strcasestr(ch_temp[n].name, text))
		{
			out("  template %5d  %s", n, ch_temp[n].name);
			found++;
		}
	}
	out(found>=30 ? "(first 30 shown)" : found ? "%d found." : "Nothing found.", found);
}

/* an address a.b.c.d as the server stores it (first byte lowest) */
static bool parse_addr(const char *s, unsigned int *addr)
{
	unsigned int a, b, c, d;
	char extra;

	if (sscanf(s, "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra)!=4 || a>255 || b>255 || c>255 || d>255)
	{
		return(false);
	}
	*addr = a | (b << 8) | (c << 16) | (d << 24);
	return(true);
}

static void cmd_ban(const char *what)
{
	std::string msg;
	unsigned int addr;
	int co;

	if (!*what)
	{
		out("Usage: ban <player|a.b.c.d>   (bans the class C network)");
		return;
	}
	if (parse_addr(what, &addr))
	{
		ban_address("Console", addr, msg);
		xlog("Console: ban %s: %s", what, msg.c_str());
		out("%s", msg.c_str());
		return;
	}
	if (!(co = find_char(what)))
	{
		return;
	}
	if (!IS_PLAYER(co))
	{
		out("%s is not a player.", ch[co].name);
		return;
	}
	ban_character("Console", co, msg);
	xlog("Console: ban %s (%d): %s", ch[co].name, co, msg.c_str());
	out("%s", msg.c_str());
	if (ch[co].used==USE_ACTIVE && ch[co].player)
	{
		plr_logout(co, ch[co].player, LO_IDLE);
		ch[co].flags |= CF_KICKED;
		out("Kicked %s.", ch[co].name);
	}
}

static void cmd_unban(const char *what)
{
	if (!*what || !isdigit((unsigned char)*what))
	{
		out("Usage: unban <number from bans>");
		return;
	}
	if (!ban_remove(atoi(what)))
	{
		out("No ban number %s.", what);
		return;
	}
	xlog("Console: removed ban %s", what);
	out("Removed ban %s.", what);
}

static void cmd_bans(const char *)
{
	std::vector<std::string> all = ban_list();

	for (const std::string &l : all)
	{
		out("%s", l.c_str());
	}
	out("%d ban(s).", (int)all.size());
}

static void cmd_config(const char *args)
{
	if (strcasecmp(args, "reload")!=0)
	{
		out("Usage: config reload   (re-read server.conf)");
		return;
	}
	if (config_load("server.conf"))
	{
		out("server.conf has errors (see the log); the lines that could be read are in effect.");
	}
	log_configure();
	checkpoint_configure();
	xlog("Console: reloaded server.conf");
	out("Reloaded server.conf (god password, export_dir, log, checkpoint and console settings).");
}

static void cmd_save(const char *)
{
	world.sync(true);
	if (checkpoint_now())
	{
		out("Data files written to disk; checkpoint being written (see the log).");
	}
	else
	{
		out("Data files written to disk; a checkpoint is still being written, none taken.");
	}
}

static void cmd_shutdown(const char *args)
{
	char *end;
	long minutes;

	if (!*args || strcasecmp(args, "now")==0)
	{
		xlog("Console: shutdown requested");
		quit = 1;
		return;
	}
	if (strcasecmp(args, "cancel")==0)
	{
		if (!shutdown_at)
		{
			out("No shutdown is planned.");
			return;
		}
		shutdown_at = 0;
		do_announce(0, 0, "The shutdown has been cancelled.\n");
		xlog("Console: shutdown cancelled");
		out("Shutdown cancelled.");
		return;
	}
	minutes = strtol(args, &end, 10);
	if (end==args || minutes<1 || minutes>1440 || (*end && *end!=' ' && *end!='\t'))
	{
		out("Usage: shutdown [now | <minutes 1-1440> [reason] | cancel]");
		return;
	}
	while (*end==' ' || *end=='\t')
	{
		end++;
	}
	shutdown_reason = end;
	shutdown_at = time(NULL) + minutes * 60;
	announce_shutdown(minutes * 60);
	shutdown_next = next_warning_below(minutes * 60);
	out("Shutdown in %ld minute(s); players are warned every minute and at 30 and 10 seconds. "
	    "shutdown cancel stops it.", minutes);
}

static const struct
{
	const char *name;
	void (*run)(const char *args);
} commands[] = {
	{ "help", cmd_help }, { "?", cmd_help },
	{ "log", cmd_log },
	{ "who", cmd_who },
	{ "stats", cmd_stats },
	{ "say", cmd_say },
	{ "kick", cmd_kick },
	{ "reset-password", cmd_reset_password_live },
	{ "respawn", cmd_respawn_live },
	{ "info", cmd_info },
	{ "find", cmd_find },
	{ "ban", cmd_ban },
	{ "unban", cmd_unban },
	{ "bans", cmd_bans },
	{ "config", cmd_config },
	{ "save", cmd_save },
	{ "shutdown", cmd_shutdown }, { "quit", cmd_shutdown }, { "exit", cmd_shutdown },
};

static void run_line(std::string line)
{
	if (following)      /* any line ends log follow; a command in it still runs */
	{
		following = false;
		log_set_echo(log_warnings_wanted() ? LogEcho::warnings : LogEcho::none);
		out("(stopped following the log)");
	}

	size_t a = line.find_first_not_of(" \t\r");
	size_t b = line.find_last_not_of(" \t\r");
	std::string cmd, args;
	size_t sp;

	if (a==std::string::npos)
	{
		return;
	}
	line = line.substr(a, b - a + 1);
	sp = line.find_first_of(" \t");
	cmd = line.substr(0, sp);
	if (sp!=std::string::npos)
	{
		args = line.substr(line.find_first_not_of(" \t", sp));
	}
	if (cmd[0]=='/' || cmd[0]=='#')     /* tolerate in-game habits: /save, #who */
	{
		cmd.erase(0, 1);
	}

	for (const auto &c : commands)
	{
		if (strcasecmp(cmd.c_str(), c.name)==0)
		{
			c.run(args.c_str());
			return;
		}
	}
	out("Unknown command \"%s\" (type help).", cmd.c_str());
}

void console_start(int port)
{
	struct pollfd p = { 0, POLLIN, 0 };

	started = time(NULL);
	/* no usable stdin (closed or not readable): run without a console */
	enabled = poll(&p, 1, 0)>=0 && !(p.revents & (POLLNVAL | POLLERR));
	out("Server running on port %d. The log is in %s (console: log [lines]).", port, log_file_name());
	if (enabled)
	{
		out("Console ready: type help for the commands.");
	}
}

void console_poll(void)
{
	struct pollfd p = { 0, POLLIN, 0 };
	char buf[512];
	ssize_t len;
	size_t nl;

	shutdown_countdown();
	if (!enabled || poll(&p, 1, 0)<=0)
	{
		return;
	}
	len = read(0, buf, sizeof(buf));
	if (len<=0)
	{
		enabled = false;        /* end of input (e.g. /dev/null): keep serving, stop reading */
		return;
	}
	pending.append(buf, (size_t)len);
	while ((nl = pending.find('\n'))!=std::string::npos)
	{
		std::string line = pending.substr(0, nl);

		pending.erase(0, nl + 1);
		run_line(line);
	}
	if (pending.size()>4096)
	{
		pending.clear();        /* not a terminal user: drop it */
	}
}
