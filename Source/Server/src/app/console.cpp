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
#include "net/connection.h"
#include "storage/storage.h"
#include "app/cli.h"
#include "app/console.h"
#include "core/world.h"
#include "app/app.h"
#include "app/game.h"
#include "app/lineedit.h"
#include "app/content_commands.h"
#include "app/player_commands.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/god/god.h"

#define WARNINGS_PER_MINUTE 10
#define MAX_SESSIONS        8
#define SOCKET_NAME         "server.sock"

#define HISTORY_FILE "console_history"

Console::Console() : editor(std::make_unique<LineEditor>())
{}

Console::~Console() = default;

/* text for the server's own terminal (log lock held) */
void Console::terminal_write_locked(const std::string &text)
{
    if (colour && text.compare(0, 2, "! ") == 0) {
        editor->print("\x1b[33m" + text.substr(0, text.size() - 1) + "\x1b[0m\n");
    } else {
        editor->print(text);
    }
}

bool Console::colour_wanted(void)
{
    const char *t = getenv("TERM");

    return isatty(1) && !getenv("NO_COLOR") && t && strcmp(t, "dumb");
}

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

void Console::announce_shutdown(long left)
{
    char when[64];

    if (left >= 60) {
        snprintf(when, sizeof(when), "%ld minute%s", left / 60, left >= 120 ? "s" : "");
    } else {
        snprintf(when, sizeof(when), "%ld seconds", left);
    }
    game().announcer.announce(Character(), Character(), "The server shuts down in %s%s%s\n", when,
                              shutdown_reason.empty() ? "." : ": ", shutdown_reason.c_str());
    xlog("Console: shutdown in %s%s%s", when, shutdown_reason.empty() ? "" : ": ", shutdown_reason.c_str());
}

/* once per game loop pass: warnings, then the shutdown itself */
void Console::shutdown_countdown(void)
{
    long left;

    if (!shutdown_at || app().quitting()) {
        return;
    }
    left = (long)(shutdown_at - time(NULL));
    if (left <= 0) {
        shutdown_at = 0;
        game().announcer.announce(Character(), Character(), "The server is shutting down now.\n");
        xlog("Console: planned shutdown");
        app().request_quit();
        return;
    }
    if (left <= shutdown_next) {
        announce_shutdown(shutdown_next);
        shutdown_next = next_warning_below(shutdown_next);
    }
}

void Console::out(const char *format, ...)
{
    va_list args;
    char buf[2048];

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    out_text(buf);
}

/* the same for a text of any length */
void Console::out_text(const std::string &text)
{
    if (current && current->fd >= 0) {
        std::lock_guard<std::mutex> lock(sessions_mutex);

        current->outbuf += text + "\n";
    } else {
        app().log.locked([&] { terminal_write_locked(text + "\n"); });
    }
}

/* every log line (log lock held; maybe the checkpoint thread): to the
   sessions that want it - all of them while starting/stopping or
   following, else only warnings, rate-limited per session */
void Console::log_listener(const char *line, bool warn, LogEcho mode)
{
    app().console.log_line(line, warn, mode);
}

void Console::log_line(const char *line, bool warn, LogEcho mode)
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
int Console::find_player(const char *name)
{
    int co = Character::find(name).nr();

    if (!co || !(Character(co).sane() && Character(co).is_player())) {
        out("No player named %s.", name);
        return 0;
    }
    return co;
}

void Console::cmd_who(const char *)
{
    int n, cn, count = 0;
    unsigned int a;

    for (n = 1; n < MAXPLAYER; n++) {
        if (!game().net.connection(n).sock) {
            continue;
        }
        cn = game().net.connection(n).usnr;
        a = game().net.connection(n).addr;
        if (cn > 0 && cn < MAXCHARS && Character(cn)->connection == n) {
            out("  %-20s cn %-5d at %4d,%-4d from %u.%u.%u.%u%s", Character(cn)->name, cn, Character(cn)->x,
                Character(cn)->y, a & 255, (a >> 8) & 255, (a >> 16) & 255, a >> 24,
                Character(cn).has(CF_GOD | CF_IMP) ? " (staff)" : "");
        } else {
            out("  %-20s from %u.%u.%u.%u", "(logging in)", a & 255, (a >> 8) & 255, (a >> 16) & 255, a >> 24);
        }
        count++;
    }
    out("%d connection(s).", count);
}

void Console::cmd_stats(const char *)
{
    long up = (long)(time(NULL) - started);
    int n, cn, online = 0;

    for (n = 1; n < MAXPLAYER; n++) {
        cn = game().net.connection(n).usnr;
        if (game().net.connection(n).sock && cn > 0 && cn < MAXCHARS && Character(cn)->connection == n &&
            Character(cn)->used == USE_ACTIVE) {
            online++;
        }
    }
    out("Up %ldd %02ld:%02ld:%02ld (this run), tick %d, %d player(s) online (most ever %d).", up / 86400,
        (up / 3600) % 24, (up / 60) % 60, up % 60, globals()->ticker, online, globals()->max_online);
    out("Traffic: %.1f MB sent, %.1f MB received.", globals()->send / 1048576.0, globals()->recv / 1048576.0);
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

void Console::cmd_say(const char *text)
{
    if (!*text) {
        out("Usage: say <text>");
        return;
    }
    game().announcer.announce(Character(), Character(), "Server: %s\n", text);
    xlog("Console: announced \"%s\"", text);
}

void Console::cmd_kick(const char *name)
{
    int co;

    if (!*name) {
        out("Usage: kick <player>");
        return;
    }
    if (!(co = find_player(name))) {
        return;
    }
    if (Character(co)->used != USE_ACTIVE || !Character(co)->connection) {
        out("%s is not online.", Character(co)->name);
        return;
    }
    game().login.log_out(Character(co), Character(co)->connection, LO_IDLE); /* like the god command #kick */
    Character(co)->flags |= CF_KICKED;
    xlog("Console: kicked %s (%d)", Character(co)->name, co);
    out("Kicked %s.", Character(co)->name);
}

/* a command that merc-server has too: its answer, and whether it worked (what an @once client's exit status says) */
void Console::answer(int status, const std::string &msg)
{
    failed = status != 0;
    out_text(msg);
}

void Console::cmd_players(const char *text)
{
    std::string msg;
    const int status = players_list(text, msg);

    answer(status, msg);
}

void Console::cmd_player(const char *who)
{
    std::string msg;
    const int status = player_show(who, msg);

    answer(status, msg);
}

void Console::cmd_player_set(const char *what)
{
    std::string msg;
    const int status = player_set(what, msg);

    answer(status, msg);
}

void Console::cmd_load_content_live(const char *dir)
{
    std::string msg;
    const int status = bring_in_content(dir, WorldIs::running, msg);

    xlog("Console: %s", msg.c_str());
    answer(status, msg);
}

void Console::cmd_reset_password_live(const char *name)
{
    std::string msg;

    if (!*name) {
        out("Usage: reset-password <player>");
        return;
    }
    const int status = admin_reset_password(name, msg);

    if (status == 0) {
        xlog("Console: %s", msg.c_str());
    }
    answer(status, msg);
}

void Console::cmd_respawn_live(const char *what)
{
    std::string msg;

    if (!*what) {
        out("Usage: respawn <template-number|name>");
        return;
    }
    const int status = admin_respawn(what, true, msg);

    if (status == 0 && strchr(msg.c_str(), '\n') == nullptr && strstr(msg.c_str(), "will be reset")) {
        xlog("Console: %s", msg.c_str());
    }
    answer(status, msg);
}

void Console::cmd_log(const char *args)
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
int Console::find_char(const char *what)
{
    int co;

    if (*what && strspn(what, "0123456789") == strlen(what)) /* all digits: a number */
    {
        co = atoi(what);
        if (!Character(co).sane() || Character(co)->used == USE_EMPTY) {
            out("No character %s.", what);
            return 0;
        }
        return co;
    }
    if (!(co = Character::find(what).nr())) {
        out("No character named %s.", what);
    }
    return co;
}

void Console::cmd_info(const char *what)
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
    pts = Character(co)->points_tot;
    state = Character(co).is_body()             ? "a body"
            : Character(co)->used == USE_ACTIVE ? (Character(co)->connection ? "online" : "active")
                                                : "offline";
    if (Character(co).is_player()) {
        out("%s %s (%d), player, %s. Exp %s, %s to the next rank.", who_rank_name[Ranks::rank_of(pts)],
            Character(co)->name, co, state, int2str(pts).c_str(), int2str(Ranks::to_next(pts)).c_str());
    } else {
        out("%s %s (%d), NPC from template %d, %s.", who_rank_name[Ranks::rank_of(pts)], Character(co)->name, co,
            Character(co)->temp, state);
    }
    out("  Pos %d,%d. HP %d/%d, End %d/%d, Mana %d/%d.", Character(co)->x, Character(co)->y, Character(co)->a_hp / 1000,
        Character(co)->hp[ST_TOTAL], Character(co)->a_end / 1000, Character(co)->end[ST_TOTAL],
        Character(co)->a_mana / 1000, Character(co)->mana[ST_TOTAL]);
    out("  Gold %d.%02dG, bank %d.%02dG. Armor %d, weapon %d, alignment %d.", Character(co)->gold / 100,
        Character(co)->gold % 100, Character(co)->player.bank / 100, Character(co)->player.bank % 100,
        Character(co)->armor, Character(co)->weapon, Character(co)->alignment);
    if (Character(co).is_player()) {
        t = Character(co)->total_online_time;
        out("  Deaths %d, saved by the gods %d. Online %ud %uh %um in all%s.", Character(co)->player.deaths,
            Character(co)->player.times_saved, t / hours(24), t / hours(1) % 24, t / minutes(1) % 60,
            Character(co).is_god()   ? "; god"
            : Character(co).is_imp() ? "; imp"
                                     : "");
        out("  Kills: %d below / %d at / %d above own rank; %d players, %d shopkeepers.",
            Character(co)->player.kills_below, Character(co)->player.kills_at, Character(co)->player.kills_above,
            Character(co)->player.player_kills, Character(co)->player.shop_kills);
    }
}

/* characters and templates whose name contains <text> */
void Console::cmd_find(const char *text)
{
    int n, found = 0;

    if (strlen(text) < 2) {
        out("Usage: find <at least 2 letters of a name>");
        return;
    }
    for (Character co : Character::all()) {
        if (!(found < 30)) {
            break;
        }
        if (!co.is_body() && strcasestr(co->name, text)) {
            out("  char %5d  %-20s %s%s at %d,%d", co.nr(), co->name, co.is_player() ? "player" : "NPC",
                co->used == USE_ACTIVE && co->connection ? " (online)" : "", co->x, co->y);
            found++;
        }
    }
    for (n = 1; n < MAXTCHARS && found < 30; n++) {
        if (CharTemplate(n)->used != USE_EMPTY && strcasestr(CharTemplate(n)->name, text)) {
            out("  template %5d  %-20s %s", n, CharTemplate(n)->name, CharTemplate(n).standing().c_str());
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

void Console::cmd_ban(const char *what)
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
    if (!Character(co).is_player()) {
        out("%s is not a player.", Character(co)->name);
        return;
    }
    ban_character("Console", co, msg);
    xlog("Console: ban %s (%d): %s", Character(co)->name, co, msg.c_str());
    out("%s", msg.c_str());
    if (Character(co)->used == USE_ACTIVE && Character(co)->connection) {
        game().login.log_out(Character(co), Character(co)->connection, LO_IDLE);
        Character(co)->flags |= CF_KICKED;
        out("Kicked %s.", Character(co)->name);
    }
}

void Console::cmd_unban(const char *what)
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

void Console::cmd_bans(const char *)
{
    std::vector<std::string> all = ban_list();

    for (const std::string &l : all) {
        out("%s", l.c_str());
    }
    out("%d ban(s).", (int)all.size());
}

void Console::cmd_config(const char *args)
{
    if (strcasecmp(args, "reload") != 0) {
        out("Usage: config reload   (re-read server.conf)");
        return;
    }
    if (app().config.load("server.conf")) {
        out("server.conf has errors (see the log); the lines that could be read are in effect.");
    }
    app().log.configure();
    if (!app().quitting()) { /* the shutdown is shown whole */
        app().log.echo_for_console();
    }
    app().checkpoints.configure();
    xlog("Console: reloaded server.conf");
    out("Reloaded server.conf (god password, export_dir, log, checkpoint and console settings).");
}

void Console::cmd_save(const char *)
{
    storage().sync(true);
    if (app().checkpoints.now()) {
        out("The world is saved in world.db; checkpoint being written (see the log).");
    } else {
        out("The world is saved in world.db; a checkpoint is still being written, none taken.");
    }
}

void Console::cmd_shutdown(const char *args)
{
    char *end;
    long minutes;

    if (!*args || strcasecmp(args, "now") == 0) {
        xlog("Console: shutdown requested");
        app().request_quit();
        return;
    }
    if (strcasecmp(args, "cancel") == 0) {
        if (!shutdown_at) {
            out("No shutdown is planned.");
            return;
        }
        shutdown_at = 0;
        game().announcer.announce(Character(), Character(), "The shutdown has been cancelled.\n");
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
void Console::cmd_detach(const char *)
{
    if (current->fd < 0) {
        out("This is the server's own terminal: use shutdown to stop the server.");
        return;
    }
    out("Detached; the server keeps running.");
    current->closing = true;
}

/* prefix: may be shortened (only commands that change nothing) */
const Console::Command Console::commands[] = {
        {"help", &Console::cmd_help, true, {}},
        {"?", &Console::cmd_help, false, {}},
        {"log",
         &Console::cmd_log,
         true,
         {{"log [lines]", "the last lines of the log (default 20)"}, {"log follow", "show the live log until Enter"}}},
        {"who", &Console::cmd_who, true, {{"who", "players online"}}},
        {"stats", &Console::cmd_stats, true, {{"stats", "uptime, players, traffic"}}},
        {"info", &Console::cmd_info, true, {{"info <player|number>", "a character's details"}}},
        {"find", &Console::cmd_find, true, {{"find <name>", "characters and templates whose name contains it"}}},
        {"bans", &Console::cmd_bans, true, {{"bans", "list the bans"}}},
        {"say", &Console::cmd_say, false, {{"say <text>", "announce <text> to everyone online"}}},
        {"kick", &Console::cmd_kick, false, {{"kick <player>", "log a player out"}}},
        {"players",
         &Console::cmd_players,
         true,
         {{"players [text]", "all players (or those with the text in their name)"}}},
        {"player", &Console::cmd_player, true, {{"player <number|name>", "a player's whole record"}}},
        {"player-set",
         &Console::cmd_player_set,
         false,
         {{"player-set <number> \"...\"", "change fields of it (Studio's Players workspace does)"}}},
        {"load-content",
         &Console::cmd_load_content_live,
         false,
         {{"load-content [dir]", "bring the content files into the running world (Studio's Push to the server does)"}}},
        {"reset-password",
         &Console::cmd_reset_password_live,
         false,
         {{"reset-password <player>", "new login keys (their login file stops working)"}}},
        {"respawn",
         &Console::cmd_respawn_live,
         false,
         {{"respawn <number|name>", "reset an NPC template now / list templates"}}},
        {"ban",
         &Console::cmd_ban,
         false,
         {{"ban <player|a.b.c.d>", "ban a player's networks (and kick) / an address's class C net"}}},
        {"unban", &Console::cmd_unban, false, {{"unban <number>", "remove a ban"}}},
        {"config", &Console::cmd_config, false, {{"config reload", "re-read server.conf"}}},
        {"save", &Console::cmd_save, false, {{"save", "save the world to world.db now and take a checkpoint"}}},
        {"shutdown",
         &Console::cmd_shutdown,
         false,
         {{"shutdown [now]", "shut down cleanly now (like Ctrl+C)"},
          {"shutdown <min> [reason]", "shut down in <min> minutes, warning the players"},
          {"shutdown cancel", "cancel a planned shutdown"}}},
        {"detach", &Console::cmd_detach, true, {}},
        {"exit", &Console::cmd_detach, false, {}},
        {"quit", &Console::cmd_detach, false, {}},
};

void Console::cmd_help(const char *)
{
    out("Console commands:");
    for (const Command &c : commands) {
        for (const auto &[usage, text] : c.help) {
            out("  %-26s %s", usage, text);
        }
    }
}

std::vector<std::string> Console::command_names(void)
{
    std::vector<std::string> names;

    for (const auto &c : commands) {
        if (strcmp(c.name, "?")) {
            names.push_back(c.name);
        }
    }
    return names;
}

/* Tab: command names, and player names after the commands that take one */
std::vector<std::string> Console::complete_line(const std::string &line)
{
    std::vector<std::string> names;
    size_t sp = line.find(' ');
    std::string word = line.substr(line.rfind(' ') == std::string::npos ? 0 : line.rfind(' ') + 1);
    std::string cmd = line.substr(0, sp);

    if (sp == std::string::npos) {
        for (const std::string &c : command_names()) {
            if (strncasecmp(c.c_str(), word.c_str(), word.size()) == 0) {
                names.push_back(c);
            }
        }
        return names;
    }
    if (cmd != "info" && cmd != "kick" && cmd != "ban" && cmd != "reset-password") {
        return names;
    }
    for (Character co : Character::all()) {
        if (!(names.size() < 40)) {
            break;
        }
        if ((co->used == USE_ACTIVE || co->used == USE_NONACTIVE) && co.is_player() && !co.is_body() &&
            strncasecmp(co->name, word.c_str(), word.size()) == 0) {
            names.push_back(co->name);
        }
    }
    return names;
}

void Console::run_line(std::string line)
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
            (this->*c.run)(args.c_str());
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
                (this->*c.run)(args.c_str());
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
void Console::open_socket(void)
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
std::string Console::test_command(const char *line)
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

void Console::start(int port)
{
    struct pollfd p = {0, POLLIN, 0};
    Session term;

    started = time(NULL);
    /* no usable stdin (closed, not readable): the terminal still shows
	   warnings and the shutdown, but takes no commands */
    term.input = ::poll(&p, 1, 0) >= 0 && !(p.revents & (POLLNVAL | POLLERR));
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
        colour = colour_wanted();
        editor->set_completer([this](const std::string &l) { return complete_line(l); });
        editor->load_history(HISTORY_FILE);
        app().log.locked([this] { editor->start("merc> ", colour); });
    }
    app().log.set_listener(log_listener);
    out("Server running on port %d. The log is in %s (console: log [lines]).", port, app().log.file_name());
    if (term.input) {
        out("Console ready: type help for the commands. Other shells: merc-server attach.");
    }
}

/* send what a session has queued (main thread) */
void Console::flush_session(Session &s)
{
    std::lock_guard<std::mutex> lock(sessions_mutex);
    ssize_t n;

    while (!s.outbuf.empty()) {
        n = send(s.fd, s.outbuf.data(), s.outbuf.size(), MSG_NOSIGNAL | MSG_DONTWAIT);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            const bool full = n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK);

            if (full && !s.stuck_since) {
                s.stuck_since = time(NULL);
            }
            if ((n < 0 && !full) || (full && time(NULL) - s.stuck_since >= reader_patience)) {
                s.closing = true;
                s.outbuf.clear();
            }
            break;
        }
        s.stuck_since = 0;
        s.outbuf.erase(0, (size_t)n);
    }
}

/* run the complete lines a session has typed */
void Console::run_lines(Session &s)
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
        failed = false;
        run_line(line);
        if (s.once) {
            std::lock_guard<std::mutex> lock(sessions_mutex);

            s.outbuf += failed ? ONCE_FAILED : ONCE_DONE;
        }
        current = &sessions.front();
    }
    if (s.in.size() > 65536) {
        s.in.clear(); /* not someone typing: drop it */
    }
}

void Console::poll(void)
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

        if (!s.input || s.closing || ::poll(&p, 1, 0) <= 0) {
            continue;
        }
        len = s.fd < 0 ? read(0, buf, sizeof(buf)) : recv(s.fd, buf, sizeof(buf), MSG_DONTWAIT);
        if (len < 0 && (errno == EAGAIN || errno == EINTR)) {
            continue;
        }
        if (s.fd < 0 && len > 0 && editor->active()) {
            std::vector<std::string> lines;
            bool more = true;

            app().log.locked([&] { more = editor->feed(buf, (size_t)len, lines); });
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
                const bool stuck = i->stuck_since != 0;

                {
                    std::lock_guard<std::mutex> lock(sessions_mutex);

                    close(i->fd);
                    i = sessions.erase(i);
                }
                if (stuck) {
                    xlog("Console: dropped an attached session that stopped reading");
                }
                continue;
            }
        }
        ++i;
    }
}

void Console::finish(void)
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
    app().log.locked([this] { editor->stop(); });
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
