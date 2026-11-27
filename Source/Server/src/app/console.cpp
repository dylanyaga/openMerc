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
#include <functional>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <list>
#include <mutex>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <string>
#include <strings.h>
#include <unistd.h>

#include "core/server.h"
#include "storage/storage.h"
#include "app/cli.h"
#include "app/console.h"
#include "storage/checkpoint.h"
#include "core/world.h"
#include "app/app.h"
#include "app/lineedit.h"

extern volatile int quit;

static time_t started;

/* who is typing: the terminal the server runs in, or a client that
   attached through the console socket (merc-server attach / status / stop) */
struct Session {
    int fd = -1;            /* socket; -1 = the terminal (stdin/stdout) */
    bool input = true;      /* still reading (terminal: stdin usable) */
    bool once = false;      /* "@once <command>": run it, reply, close (status, stop) */
    bool closing = false;   /* close once the output is sent */
    bool following = false; /* log follow: every log line until Enter */
    std::string in, outbuf; /* typed, not yet a line / to send */
    time_t warn_minute = 0; /* warnings shown this minute (at most WARNINGS_PER_MINUTE) */
    int warn_shown = 0;
};

#define WARNINGS_PER_MINUTE 10
#define MAX_SESSIONS        8
#define SOCKET_NAME         "server.sock"

static std::list<Session> sessions; /* the terminal first */
static std::mutex sessions_mutex;   /* the log listener runs on other threads too */
static Session *current = nullptr;  /* the session whose command is running */
static int listen_fd = -1;

static LineEditor editor;   /* the terminal's input line, if it is a tty */
static bool colour = false; /* warnings in colour on the terminal */

#define HISTORY_FILE "console_history"

/* text for the server's own terminal (log lock held) */
static void terminal_write_locked(const std::string &text)
{
    if (colour && text.compare(0, 2, "! ") == 0) {
        editor.print("\x1b[33m" + text.substr(0, text.size() - 1) + "\x1b[0m\n");
    } else {
        editor.print(text);
    }
}

bool console_colour_wanted(void)
{
    const char *t = getenv("TERM");

    return isatty(1) && !getenv("NO_COLOR") && t && strcmp(t, "dumb");
}

/* a shutdown with a countdown (shutdown <minutes> [reason]) */
static time_t shutdown_at = 0; /* 0 = none planned */
static std::string shutdown_reason;
static long shutdown_next = 0; /* next warning at this many seconds left */

/* the warnings players get: every minute, then 30 and 10 seconds before */
static long next_warning_below(long left)
{
    if (left > 60) {
        return ((left - 1) / 60) * 60;
    }
    if (left > 30) {
        return 30;
    }
    if (left > 10) {
        return 10;
    }
    return 0;
}

static void announce_shutdown(long left)
{
    char when[64];

    if (left >= 60) {
        snprintf(when, sizeof(when), "%ld minute%s", left / 60, left >= 120 ? "s" : "");
    } else {
        snprintf(when, sizeof(when), "%ld seconds", left);
    }
    do_announce(0, 0, "The server shuts down in %s%s%s\n", when, shutdown_reason.empty() ? "." : ": ",
                shutdown_reason.c_str());
    xlog("Console: shutdown in %s%s%s", when, shutdown_reason.empty() ? "" : ": ", shutdown_reason.c_str());
}

/* once per game loop pass: warnings, then the shutdown itself */
static void shutdown_countdown(void)
{
    long left;

    if (!shutdown_at || quit) {
        return;
    }
    left = (long)(shutdown_at - time(NULL));
    if (left <= 0) {
        shutdown_at = 0;
        do_announce(0, 0, "The server is shutting down now.\n");
        xlog("Console: planned shutdown");
        quit = 1;
        return;
    }
    if (left <= shutdown_next) {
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
    if (current && current->fd >= 0) {
        std::lock_guard<std::mutex> lock(sessions_mutex);

        current->outbuf += buf;
        current->outbuf += '\n';
    } else {
        std::string text = std::string(buf) + "\n";

        app().log.locked([&] { terminal_write_locked(text); });
    }
}

/* every log line (log lock held; maybe the checkpoint thread): to the
   sessions that want it - all of them while starting/stopping or
   following, else only warnings, rate-limited per session */
static void console_log_line(const char *line, bool warn, LogEcho mode)
{
    std::lock_guard<std::mutex> lock(sessions_mutex);
    time_t now = time(NULL);

    for (Session &s : sessions) {
        std::string text;

        if (s.once) {
            continue;
        }
        if (mode == LogEcho::all || s.following) {
            text = std::string(line) + "\n";
        } else if (mode == LogEcho::warnings && warn) {
            if (now / 60 != s.warn_minute) {
                s.warn_minute = now / 60;
                s.warn_shown = 0;
            }
            if (s.warn_shown < WARNINGS_PER_MINUTE) {
                text = std::string("! ") + line + "\n";
            } else if (s.warn_shown == WARNINGS_PER_MINUTE) {
                text = "! (more warnings this minute: see the log)\n";
            }
            s.warn_shown++;
        }
        if (text.empty()) {
            continue;
        }
        if (s.fd < 0) {
            terminal_write_locked(text); /* the log lock is held: no mixing */
        } else if (s.outbuf.size() < (1u << 20)) {
            s.outbuf += text;
        }
    }
}

/* an online player by exact or unique-prefix name (like the god commands) */
static int find_player(const char *name)
{
    int co = do_lookup_char(name);

    if (!co || !IS_SANEPLAYER(co)) {
        out("No player named %s.", name);
        return 0;
    }
    return co;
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
    out("  save                       save the world to world.db now and take a checkpoint");
    out("  shutdown [now]             shut down cleanly now (like Ctrl+C)");
    out("  shutdown <min> [reason]    shut down in <min> minutes, warning the players");
    out("  shutdown cancel            cancel a planned shutdown");
}

static void cmd_who(const char *)
{
    int n, cn, count = 0;
    unsigned int a;

    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        cn = player[n].usnr;
        a = player[n].addr;
        if (cn > 0 && cn < MAXCHARS && world.chars[cn].player == n) {
            out("  %-20s cn %-5d at %4d,%-4d from %u.%u.%u.%u%s", world.chars[cn].name, cn, world.chars[cn].x,
                world.chars[cn].y, a & 255, (a >> 8) & 255, (a >> 16) & 255, a >> 24,
                (world.chars[cn].flags & (CF_GOD | CF_IMP)) ? " (staff)" : "");
        } else {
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

    for (n = 1; n < MAXPLAYER; n++) {
        cn = player[n].usnr;
        if (player[n].sock && cn > 0 && cn < MAXCHARS && world.chars[cn].player == n &&
            world.chars[cn].used == USE_ACTIVE) {
            online++;
        }
    }
    out("Up %ldd %02ld:%02ld:%02ld (this run), tick %d, %d player(s) online (most ever %d).", up / 86400,
        (up / 3600) % 24, (up / 60) % 60, up % 60, world.globals->ticker, online, world.globals->max_online);
    out("Traffic: %.1f MB sent, %.1f MB received.", world.globals->send / 1048576.0, world.globals->recv / 1048576.0);
    {
        char buf[300];

        storage().describe(buf, sizeof(buf));
        out("Storage: %s.", buf);
    }
    if (shutdown_at) {
        long left = (long)(shutdown_at - time(NULL));

        out("Shutdown planned in %ldm %02lds%s%s.", left / 60, left % 60, shutdown_reason.empty() ? "" : ": ",
            shutdown_reason.c_str());
    }
}

static void cmd_say(const char *text)
{
    if (!*text) {
        out("Usage: say <text>");
        return;
    }
    do_announce(0, 0, "Server: %s\n", text);
    xlog("Console: announced \"%s\"", text);
}

static void cmd_kick(const char *name)
{
    int co;

    if (!*name) {
        out("Usage: kick <player>");
        return;
    }
    if (!(co = find_player(name))) {
        return;
    }
    if (world.chars[co].used != USE_ACTIVE || !world.chars[co].player) {
        out("%s is not online.", world.chars[co].name);
        return;
    }
    plr_logout(co, world.chars[co].player, LO_IDLE); /* like the god command #kick */
    world.chars[co].flags |= CF_KICKED;
    xlog("Console: kicked %s (%d)", world.chars[co].name, co);
    out("Kicked %s.", world.chars[co].name);
}

static void cmd_reset_password_live(const char *name)
{
    std::string msg;

    if (!*name) {
        out("Usage: reset-password <player>");
        return;
    }
    if (admin_reset_password(name, msg) == 0) {
        xlog("Console: %s", msg.c_str());
    }
    out("%s", msg.c_str());
}

static void cmd_respawn_live(const char *what)
{
    std::string msg;

    if (!*what) {
        out("Usage: respawn <template-number|name>");
        return;
    }
    if (admin_respawn(what, true, msg) == 0 && strchr(msg.c_str(), '\n') == nullptr &&
        strstr(msg.c_str(), "will be reset")) {
        xlog("Console: %s", msg.c_str());
    }
    out("%s", msg.c_str());
}

static void cmd_log(const char *args)
{
    int n;

    if (strcasecmp(args, "follow") == 0 || strcasecmp(args, "f") == 0) {
        out("Following the log; press Enter to stop.");
        {
            std::lock_guard<std::mutex> lock(sessions_mutex);

            current->following = true;
        }
        return;
    }
    n = *args ? atoi(args) : 20;

    if (n < 1 || n > 5000) {
        out("Usage: log [lines]   (1-5000, default 20), or: log follow");
        return;
    }
    for (const std::string &l : app().log.tail(n)) {
        out("%s", l.c_str());
    }
}

/* a character by name (players first, like the god commands) or number */
static int find_char(const char *what)
{
    int co;

    if (*what && strspn(what, "0123456789") == strlen(what)) /* all digits: a number */
    {
        co = atoi(what);
        if (!IS_SANECHAR(co) || world.chars[co].used == USE_EMPTY) {
            out("No character %s.", what);
            return 0;
        }
        return co;
    }
    if (!(co = do_lookup_char(what))) {
        out("No character named %s.", what);
    }
    return co;
}

static void cmd_info(const char *what)
{
    int co, pts;
    unsigned int t;
    const char *state;

    if (!*what) {
        out("Usage: info <player|character number>");
        return;
    }
    if (!(co = find_char(what))) {
        return;
    }
    pts = world.chars[co].points_tot;
    state = (world.chars[co].flags & CF_BODY)    ? "a body"
            : world.chars[co].used == USE_ACTIVE ? (world.chars[co].player ? "online" : "active")
                                                 : "offline";
    if (IS_PLAYER(co)) {
        out("%s %s (%d), player, %s. Exp %s, %s to the next rank.", who_rank_name[points2rank(pts)],
            world.chars[co].name, co, state, int2str(pts), int2str(points_tolevel(pts)));
    } else {
        out("%s %s (%d), NPC from template %d, %s.", who_rank_name[points2rank(pts)], world.chars[co].name, co,
            world.chars[co].temp, state);
    }
    out("  Pos %d,%d. HP %d/%d, End %d/%d, Mana %d/%d.", world.chars[co].x, world.chars[co].y,
        world.chars[co].a_hp / 1000, world.chars[co].hp[5], world.chars[co].a_end / 1000, world.chars[co].end[5],
        world.chars[co].a_mana / 1000, world.chars[co].mana[5]);
    out("  Gold %d.%02dG, bank %d.%02dG. Armor %d, weapon %d, alignment %d.", world.chars[co].gold / 100,
        world.chars[co].gold % 100, world.chars[co].data[CHD_BANK] / 100, world.chars[co].data[CHD_BANK] % 100,
        world.chars[co].armor, world.chars[co].weapon, world.chars[co].alignment);
    if (IS_PLAYER(co)) {
        t = world.chars[co].total_online_time;
        out("  Deaths %d, saved by the gods %d. Online %ud %uh %um in all%s.", world.chars[co].data[CHD_DEATHS],
            world.chars[co].data[CHD_SAVED], t / (TICKS * 86400), t / (TICKS * 3600) % 24, t / (TICKS * 60) % 60,
            (world.chars[co].flags & CF_GOD)   ? "; god"
            : (world.chars[co].flags & CF_IMP) ? "; imp"
                                               : "");
        out("  Kills: %d below / %d at / %d above own rank; %d players, %d shopkeepers.",
            world.chars[co].data[CHD_KILLS_BELOW], world.chars[co].data[CHD_KILLS_AT],
            world.chars[co].data[CHD_KILLS_ABOVE], world.chars[co].data[CHD_PLAYERKILLS],
            world.chars[co].data[CHD_SHOPKILLS]);
    }
}

/* characters and templates whose name contains <text> */
static void cmd_find(const char *text)
{
    int n, found = 0;

    if (strlen(text) < 2) {
        out("Usage: find <at least 2 letters of a name>");
        return;
    }
    for (n = 1; n < MAXCHARS && found < 30; n++) {
        if (world.chars[n].used != USE_EMPTY && !(world.chars[n].flags & CF_BODY) &&
            strcasestr(world.chars[n].name, text)) {
            out("  char %5d  %-20s %s%s at %d,%d", n, world.chars[n].name, IS_PLAYER(n) ? "player" : "NPC",
                world.chars[n].used == USE_ACTIVE && world.chars[n].player ? " (online)" : "", world.chars[n].x,
                world.chars[n].y);
            found++;
        }
    }
    for (n = 1; n < MAXTCHARS && found < 30; n++) {
        if (world.char_templates[n].used != USE_EMPTY && strcasestr(world.char_templates[n].name, text)) {
            out("  template %5d  %s", n, world.char_templates[n].name);
            found++;
        }
    }
    out(found >= 30 ? "(first 30 shown)" : found ? "%d found." : "Nothing found.", found);
}

/* an address a.b.c.d as the server stores it (first byte lowest) */
static bool parse_addr(const char *s, unsigned int *addr)
{
    unsigned int a, b, c, d;
    char extra;

    if (sscanf(s, "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) != 4 || a > 255 || b > 255 || c > 255 || d > 255) {
        return false;
    }
    *addr = a | (b << 8) | (c << 16) | (d << 24);
    return true;
}

static void cmd_ban(const char *what)
{
    std::string msg;
    unsigned int addr;
    int co;

    if (!*what) {
        out("Usage: ban <player|a.b.c.d>   (bans the class C network)");
        return;
    }
    if (parse_addr(what, &addr)) {
        ban_address("Console", addr, msg);
        xlog("Console: ban %s: %s", what, msg.c_str());
        out("%s", msg.c_str());
        return;
    }
    if (!(co = find_char(what))) {
        return;
    }
    if (!IS_PLAYER(co)) {
        out("%s is not a player.", world.chars[co].name);
        return;
    }
    ban_character("Console", co, msg);
    xlog("Console: ban %s (%d): %s", world.chars[co].name, co, msg.c_str());
    out("%s", msg.c_str());
    if (world.chars[co].used == USE_ACTIVE && world.chars[co].player) {
        plr_logout(co, world.chars[co].player, LO_IDLE);
        world.chars[co].flags |= CF_KICKED;
        out("Kicked %s.", world.chars[co].name);
    }
}

static void cmd_unban(const char *what)
{
    if (!*what || !isdigit((unsigned char)*what)) {
        out("Usage: unban <number from bans>");
        return;
    }
    if (!ban_remove(atoi(what))) {
        out("No ban number %s.", what);
        return;
    }
    xlog("Console: removed ban %s", what);
    out("Removed ban %s.", what);
}

static void cmd_bans(const char *)
{
    std::vector<std::string> all = ban_list();

    for (const std::string &l : all) {
        out("%s", l.c_str());
    }
    out("%d ban(s).", (int)all.size());
}

static void cmd_config(const char *args)
{
    if (strcasecmp(args, "reload") != 0) {
        out("Usage: config reload   (re-read server.conf)");
        return;
    }
    if (app().config.load("server.conf")) {
        out("server.conf has errors (see the log); the lines that could be read are in effect.");
    }
    app().log.configure();
    checkpoint_configure();
    xlog("Console: reloaded server.conf");
    out("Reloaded server.conf (god password, export_dir, log, checkpoint and console settings).");
}

static void cmd_save(const char *)
{
    storage().sync(true);
    if (checkpoint_now()) {
        out("The world is saved in world.db; checkpoint being written (see the log).");
    } else {
        out("The world is saved in world.db; a checkpoint is still being written, none taken.");
    }
}

static void cmd_shutdown(const char *args)
{
    char *end;
    long minutes;

    if (!*args || strcasecmp(args, "now") == 0) {
        xlog("Console: shutdown requested");
        quit = 1;
        return;
    }
    if (strcasecmp(args, "cancel") == 0) {
        if (!shutdown_at) {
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
    if (end == args || minutes < 1 || minutes > 1440 || (*end && *end != ' ' && *end != '\t')) {
        out("Usage: shutdown [now | <minutes 1-1440> [reason] | cancel]");
        return;
    }
    while (*end == ' ' || *end == '\t') {
        end++;
    }
    shutdown_reason = end;
    shutdown_at = time(NULL) + minutes * 60;
    announce_shutdown(minutes * 60);
    shutdown_next = next_warning_below(minutes * 60);
    out("Shutdown in %ld minute(s); players are warned every minute and at 30 and 10 seconds. "
        "shutdown cancel stops it.",
        minutes);
}

/* leave an attached console; on the terminal it only says how to stop */
static void cmd_detach(const char *)
{
    if (current->fd < 0) {
        out("This is the server's own terminal: use shutdown to stop the server.");
        return;
    }
    out("Detached; the server keeps running.");
    current->closing = true;
}

/* prefix: may be shortened (only commands that change nothing) */
static const struct {
    const char *name;
    void (*run)(const char *args);
    bool prefix;
} commands[] = {
        {"help", cmd_help, true},
        {"?", cmd_help, false},
        {"log", cmd_log, true},
        {"who", cmd_who, true},
        {"stats", cmd_stats, true},
        {"info", cmd_info, true},
        {"find", cmd_find, true},
        {"bans", cmd_bans, true},
        {"say", cmd_say, false},
        {"kick", cmd_kick, false},
        {"reset-password", cmd_reset_password_live, false},
        {"respawn", cmd_respawn_live, false},
        {"ban", cmd_ban, false},
        {"unban", cmd_unban, false},
        {"config", cmd_config, false},
        {"save", cmd_save, false},
        {"shutdown", cmd_shutdown, false},
        {"detach", cmd_detach, true},
        {"exit", cmd_detach, false},
        {"quit", cmd_detach, false},
};

std::vector<std::string> console_command_names(void)
{
    std::vector<std::string> out;

    for (const auto &c : commands) {
        if (strcmp(c.name, "?")) {
            out.push_back(c.name);
        }
    }
    return out;
}

/* Tab: command names, and player names after the commands that take one */
static std::vector<std::string> complete_line(const std::string &line)
{
    std::vector<std::string> out;
    size_t sp = line.find(' ');
    std::string word = line.substr(line.rfind(' ') == std::string::npos ? 0 : line.rfind(' ') + 1);
    std::string cmd = line.substr(0, sp);
    int n;

    if (sp == std::string::npos) {
        for (const std::string &c : console_command_names()) {
            if (strncasecmp(c.c_str(), word.c_str(), word.size()) == 0) {
                out.push_back(c);
            }
        }
        return out;
    }
    if (cmd != "info" && cmd != "kick" && cmd != "ban" && cmd != "reset-password") {
        return out;
    }
    for (n = 1; n < MAXCHARS && out.size() < 40; n++) {
        if ((world.chars[n].used == USE_ACTIVE || world.chars[n].used == USE_NONACTIVE) &&
            (world.chars[n].flags & CF_PLAYER) && !(world.chars[n].flags & CF_BODY) &&
            strncasecmp(world.chars[n].name, word.c_str(), word.size()) == 0) {
            out.push_back(world.chars[n].name);
        }
    }
    return out;
}

static void run_line(std::string line)
{
    if (current->following) /* any line ends log follow; a command in it still runs */
    {
        {
            std::lock_guard<std::mutex> lock(sessions_mutex);

            current->following = false;
        }
        out("(stopped following the log)");
    }

    size_t a = line.find_first_not_of(" \t\r");
    size_t b = line.find_last_not_of(" \t\r");
    std::string cmd, args;
    size_t sp;

    if (a == std::string::npos) {
        return;
    }
    line = line.substr(a, b - a + 1);
    sp = line.find_first_of(" \t");
    cmd = line.substr(0, sp);
    if (sp != std::string::npos) {
        args = line.substr(line.find_first_not_of(" \t", sp));
    }
    if (cmd[0] == '/' || cmd[0] == '#') /* tolerate in-game habits: /save, #who */
    {
        cmd.erase(0, 1);
    }

    std::string matches, full;
    int found = 0;

    for (const auto &c : commands) {
        if (strcasecmp(cmd.c_str(), c.name) == 0) {
            c.run(args.c_str());
            return;
        }
    }
    /* a unique beginning of a command that changes nothing: help, log, who, ... */
    for (const auto &c : commands) {
        if (strncasecmp(cmd.c_str(), c.name, cmd.size()) == 0) {
            if (c.prefix) {
                matches += std::string(matches.empty() ? "" : ", ") + c.name;
                found++;
            } else {
                full += std::string(full.empty() ? "" : ", ") + c.name;
            }
        }
    }
    if (found == 1 && full.empty()) {
        for (const auto &c : commands) {
            if (c.prefix && strncasecmp(cmd.c_str(), c.name, cmd.size()) == 0) {
                c.run(args.c_str());
                return;
            }
        }
    }
    if (found + !full.empty() > 1 || found > 1) {
        out("\"%s\" could be: %s%s%s.", cmd.c_str(), matches.c_str(), matches.empty() || full.empty() ? "" : ", ",
            full.c_str());
    } else if (!full.empty()) {
        out("Type the whole command for that: %s.", full.c_str());
    } else {
        out("Unknown command \"%s\" (type help).", cmd.c_str());
    }
}

/* the console socket next to world.db (owner only): merc-server attach etc. */
static void open_socket(void)
{
    struct sockaddr_un addr;

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", SOCKET_NAME);
    unlink(SOCKET_NAME); /* a stale one: only one server runs per world (checked at start) */
    listen_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (listen_fd == -1 || bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) || chmod(SOCKET_NAME, 0600) ||
        listen(listen_fd, 4)) {
        xlog("Console socket %s: %s (merc-server attach/status/stop won't work)", SOCKET_NAME, strerror(errno));
        if (listen_fd != -1) {
            close(listen_fd);
            listen_fd = -1;
        }
    }
}

/* tests: run one console line as if typed in an attached session and
   return what it printed */
std::string console_test_command(const char *line)
{
    Session s;
    Session *before = current;
    std::string out_text;

    s.fd = 0x7fffffff; /* "a client": output is collected, never sent */
    current = &s;
    run_line(line);
    current = before;
    return s.outbuf;
}

void console_start(int port)
{
    struct pollfd p = {0, POLLIN, 0};
    Session term;

    started = time(NULL);
    /* no usable stdin (closed, not readable): the terminal still shows
	   warnings and the shutdown, but takes no commands */
    term.input = poll(&p, 1, 0) >= 0 && !(p.revents & (POLLNVAL | POLLERR));
    {
        struct stat st;

        /* /dev/null and the like (a service manager): no one types there */
        if (term.input && fstat(0, &st) == 0 && S_ISCHR(st.st_mode) && !isatty(0)) {
            term.input = false;
        }
    }
    {
        std::lock_guard<std::mutex> lock(sessions_mutex);

        sessions.push_back(term);
    }
    current = &sessions.front();
    open_socket();
    if (term.input) {
        colour = console_colour_wanted();
        editor.set_completer(complete_line);
        editor.load_history(HISTORY_FILE);
        app().log.locked([] { editor.start("merc> ", colour); });
    }
    app().log.set_listener(console_log_line);
    out("Server running on port %d. The log is in %s (console: log [lines]).", port, app().log.file_name());
    if (term.input) {
        out("Console ready: type help for the commands. Other shells: merc-server attach.");
    }
}

/* send what a session has queued (main thread) */
static void flush_session(Session &s)
{
    std::lock_guard<std::mutex> lock(sessions_mutex);
    ssize_t n;

    while (!s.outbuf.empty()) {
        n = send(s.fd, s.outbuf.data(), s.outbuf.size(), MSG_NOSIGNAL | MSG_DONTWAIT);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                s.closing = true;
                s.outbuf.clear();
            }
            break;
        }
        s.outbuf.erase(0, (size_t)n);
    }
}

/* run the complete lines a session has typed */
static void run_lines(Session &s)
{
    size_t nl;

    while (!s.closing && (nl = s.in.find('\n')) != std::string::npos) {
        std::string line = s.in.substr(0, nl);

        s.in.erase(0, nl + 1);
        current = &s;
        if (s.fd >= 0 && line.compare(0, 6, "@once ") == 0) {
            s.once = true;
            s.closing = true;
            line.erase(0, 6);
        }
        run_line(line);
        current = &sessions.front();
    }
    if (s.in.size() > 4096) {
        s.in.clear(); /* not someone typing: drop it */
    }
}

void console_poll(void)
{
    char buf[512];
    ssize_t len;
    int fd;

    shutdown_countdown();

    /* new attach / status / stop clients */
    while (listen_fd != -1 && (fd = accept4(listen_fd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC)) != -1) {
        std::lock_guard<std::mutex> lock(sessions_mutex);
        Session s;

        if (sessions.size() > MAX_SESSIONS) {
            close(fd);
            continue;
        }
        s.fd = fd;
        sessions.push_back(s);
    }

    for (Session &s : sessions) {
        struct pollfd p = {s.fd < 0 ? 0 : s.fd, POLLIN, 0};

        if (!s.input || s.closing || poll(&p, 1, 0) <= 0) {
            continue;
        }
        len = s.fd < 0 ? read(0, buf, sizeof(buf)) : recv(s.fd, buf, sizeof(buf), MSG_DONTWAIT);
        if (len < 0 && (errno == EAGAIN || errno == EINTR)) {
            continue;
        }
        if (s.fd < 0 && len > 0 && editor.active()) {
            std::vector<std::string> lines;
            bool more = true;

            app().log.locked([&] { more = editor.feed(buf, (size_t)len, lines); });
            for (const std::string &l : lines) {
                s.in += l + "\n";
            }
            run_lines(s);
            if (!more) {
                current = &s;
                out("This is the server's own terminal: use shutdown to stop the server.");
            }
            continue;
        }
        if (len <= 0) {
            s.input = false; /* the terminal: keep serving, stop reading; a client: gone */
            if (s.fd >= 0) {
                s.closing = true;
            }
            continue;
        }
        s.in.append(buf, (size_t)len);
        run_lines(s);
    }

    /* send queued output; drop finished clients */
    for (auto i = sessions.begin(); i != sessions.end();) {
        if (i->fd >= 0) {
            flush_session(*i);
            if (i->closing && i->outbuf.empty()) {
                std::lock_guard<std::mutex> lock(sessions_mutex);

                close(i->fd);
                i = sessions.erase(i);
                continue;
            }
        }
        ++i;
    }
}

void console_finish(void)
{
    time_t until = time(NULL) + 2;

    /* deliver the last lines (the shutdown) to attached clients */
    for (bool pending = true; pending && time(NULL) < until;) {
        pending = false;
        for (Session &s : sessions) {
            if (s.fd >= 0 && !s.outbuf.empty()) {
                flush_session(s);
                pending = pending || !s.outbuf.empty();
            }
        }
        if (pending) {
            usleep(20000);
        }
    }
    app().log.set_listener(nullptr);
    app().log.locked([] { editor.stop(); });
    {
        std::lock_guard<std::mutex> lock(sessions_mutex);

        for (Session &s : sessions) {
            if (s.fd >= 0) {
                close(s.fd);
            }
        }
        sessions.clear();
        current = nullptr;
    }
    if (listen_fd != -1) {
        close(listen_fd);
        listen_fd = -1;
        unlink(SOCKET_NAME);
    }
}
