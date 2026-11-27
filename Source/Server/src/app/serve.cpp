/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <atomic>
#include <cctype>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __USE_BSD_SIGNAL
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <sys/wait.h>
#include <errno.h>

#include "core/server.h"
#include "storage/storage.h"
#include "web/web.h"
#include "app/app.h"
#include "app/cli.h"
#include "core/world.h"
#include "app/console.h"
#include "storage/checkpoint.h"
#include "app/logfile.h"
#include "net/netserver.h"
#include "app/game.h"

volatile int quit = 0;

FILE *logfp;
static const char *log_path = "server.log";           /* reopened on SIGHUP */
static std::atomic<int> log_echo{(int)LogEcho::none}; /* serve: which lines the terminal shows */

static std::mutex log_mutex;                 /* the checkpoint writer logs from its own thread */
static volatile sig_atomic_t log_reopen = 0; /* set by SIGHUP */
static long log_max_bytes = 0;               /* rotate past this size; 0 = never */
static int log_keep = 5;
static bool log_warnings = true;
static bool log_iso = false; /* log_time_format = iso */

/* a line worth showing on the console while the server runs: the legacy
   code has no log levels, so this goes by the wording of its problem
   messages ("... failed", "PANIC", "Server too slow", "Unknown ...") */
bool log_is_warning(const char *text)
{
    static const char *const words[] = {
            "error", "fail", "panic", "too slow", "unknown", "illegal", "corrupt", "garbage", "bad coord",
    };
    char low[1300];
    size_t n;

    if (strstr(text, "Challenge failed")) /* a wrong login: routine */
    {
        return false;
    }
    for (n = 0; text[n] && n < sizeof(low) - 1; n++) {
        low[n] = (char)tolower((unsigned char)text[n]);
    }
    low[n] = 0;
    for (const char *w : words) {
        if (strstr(low, w)) {
            return true;
        }
    }
    return false;
}

static LogListener log_listener = nullptr; /* the console, while serving */

void log_set_listener(LogListener l)
{
    std::lock_guard<std::mutex> lock(log_mutex);

    log_listener = l;
}

LogEcho log_get_echo(void)
{
    return (LogEcho)log_echo.load();
}

void log_configure(void)
{
    std::lock_guard<std::mutex> lock(log_mutex);

    log_max_bytes = (long)(atof(app().config.get("log_max_mb", "50")) * 1024 * 1024);
    log_warnings = atoi(app().config.get("console_warnings", "1")) != 0;
    log_iso = strcmp(app().config.get("log_time_format", "classic"), "iso") == 0;
    log_keep = atoi(app().config.get("log_keep", "5"));
    if (log_keep < 1) {
        log_keep = 1;
    }
}

void log_set_echo(LogEcho mode)
{
    log_echo = (int)mode;
}

bool log_warnings_wanted(void)
{
    return log_warnings;
}

const char *log_file_name(void)
{
    return log_path;
}

void log_reopen_request(void)
{
    log_reopen = 1;
}

/* <log>.<keep-1> -> <log>.<keep>, ..., <log> -> <log>.1, then a new <log>
   (log_mutex held) */
static void log_rotate_locked(void)
{
    char from[512], to[512];
    int n;

    fclose(logfp);
    for (n = log_keep - 1; n >= 1; n--) {
        snprintf(from, sizeof(from), "%s.%d", log_path, n);
        snprintf(to, sizeof(to), "%s.%d", log_path, n + 1);
        rename(from, to);
    }
    snprintf(to, sizeof(to), "%s.1", log_path);
    rename(log_path, to);
    logfp = fopen(log_path, "a");
    if (!logfp) {
        logfp = stderr; /* keep logging somewhere */
    }
}

/* one finished log line: stamp it, write it to the log (and the terminal).
   warn: the caller judged it a warning (shown even while the console runs) */
static void log_line(const char *text, bool warn)
{
    std::lock_guard<std::mutex> lock(log_mutex);
    struct tm tm;
    time_t t;
    char stamp[32];

    time(&t);
    localtime_r(&t, &tm);
    if (log_iso) {
        strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S: ", &tm);
    } else {
        snprintf(stamp, sizeof(stamp), "%02d.%02d.%02d %02d:%02d:%02d: ", tm.tm_mday, tm.tm_mon + 1, tm.tm_year - 100,
                 tm.tm_hour, tm.tm_min, tm.tm_sec);
    }

    if (!logfp) {
        fprintf(stderr, "%s\n", text); /* a CLI command before any log is open */
        return;
    }
    if (log_reopen && logfp != stdout && logfp != stderr) {
        log_reopen = 0;
        fclose(logfp);
        logfp = fopen(log_path, "a");
        if (!logfp) {
            logfp = stderr;
        }
        fprintf(logfp, "%sSIGHUP: re-opened the log\n", stamp);
    }
    fprintf(logfp, "%s%s\n", stamp, text);
    fflush(logfp);
    if (logfp != stdout) {
        std::string line = std::string(stamp) + text;

        if (log_listener) {
            log_listener(line.c_str(), warn, (LogEcho)log_echo.load()); /* the console decides */
        } else if (log_echo == (int)LogEcho::all) {
            fprintf(stdout, "%s\n", line.c_str());
            fflush(stdout);
        }
    }
    if (log_max_bytes > 0 && logfp != stdout && logfp != stderr && ftell(logfp) >= log_max_bytes) {
        log_rotate_locked();
    }
}

void log_locked(const std::function<void()> &f)
{
    std::lock_guard<std::mutex> lock(log_mutex);

    f();
}

void log_terminal_line(const char *text)
{
    std::lock_guard<std::mutex> lock(log_mutex);

    fprintf(stdout, "%s\n", text);
    fflush(stdout);
}

std::vector<std::string> log_tail(int n)
{
    std::vector<std::string> lines;
    std::string chunk, data;
    FILE *f;
    long size, pos;
    int newlines = 0;

    {
        std::lock_guard<std::mutex> lock(log_mutex);
        f = fopen(log_path, "r");
    }
    if (!f) {
        return lines;
    }
    fseek(f, 0, SEEK_END);
    size = pos = ftell(f);
    /* read backwards in blocks until there are n+1 newlines (or the start) */
    while (pos > 0 && newlines <= n) {
        long len = pos >= 65536 ? 65536 : pos;

        pos -= len;
        chunk.resize((size_t)len);
        fseek(f, pos, SEEK_SET);
        if (fread(&chunk[0], 1, (size_t)len, f) != (size_t)len) {
            break;
        }
        for (char c : chunk) {
            newlines += c == '\n';
        }
        data = chunk + data;
    }
    fclose(f);
    (void)size;

    size_t start = data.size(), end = data.size();
    if (end && data[end - 1] == '\n') {
        end--;
    }
    while ((int)lines.size() < n && end > 0) {
        start = data.rfind('\n', end - 1);
        start = start == std::string::npos ? 0 : start + 1;
        lines.insert(lines.begin(), data.substr(start, end - start));
        if (start == 0) {
            break;
        }
        end = start - 1;
    }
    return lines;
}

/* disembodied server log */
void xlog(const char *format, ...)
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);

    /* server messages; the console's own "Console: ..." lines carry typed text */
    log_line(buf, log_is_warning(buf) && strncmp(buf, "Console:", 8));
}

/* server log message about a character */
void chlog(int cn, const char *format, ...)
{
    va_list args;
    char buf[1024], line[1200];
    int nr, co;
    unsigned int addr;
    const char *name;
    char *usurp = NULL;
    unsigned long long unique;

    nr = world.chars[cn].player;
    if (nr < 1 || nr > MAXPLAYER) {
        nr = 0;
    }
    if (player[nr].usnr != (unsigned int)cn) {
        nr = 0;
    }
    if (nr) {
        addr = player[nr].addr;
        unique = player[nr].unique;
    } else {
        addr = 0;
        unique = 0;
    }

    name = world.chars[cn].name;

    if ((co = world.chars[cn].data[CHD_USURP]) && IS_SANECHAR(co) && IS_PLAYER(co)) {
        usurp = world.chars[co].name;
    }

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);

    snprintf(line, sizeof(line), "%s %s%s%s(%d at %d,%d from %d.%d.%d.%d, ID=%lld): %s", name, usurp ? "[" : "",
             usurp ? usurp : "", usurp ? "] " : "", cn, world.chars[cn].x, world.chars[cn].y, addr & 255,
             (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24, unique, buf);
    /* character lines often hold what players typed: only explicit panics */
    log_line(line, strncmp(buf, "PANIC", 5) == 0);
}

/* server log about a player */
void plog(int nr, const char *format, ...)
{
    va_list args;
    char buf[1024], line[1200];
    int cn, x, y;
    unsigned int addr;
    const char *name;
    unsigned long long unique;

    cn = player[nr].usnr;
    if (cn <= 0 || cn >= MAXCHARS) {
        cn = 0;
    }
    if (world.chars[cn].player != nr) {
        cn = 0;
    }
    if (cn) {
        name = world.chars[cn].name;
        x = world.chars[cn].x;
        y = world.chars[cn].y;
    } else {
        x = 0;
        y = 0;
        name = "*unknown*";
    }

    addr = player[nr].addr;
    unique = player[nr].unique;

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);

    snprintf(line, sizeof(line), "%s (%d at %d,%d from %d.%d.%d.%d, ID=%lld): %s", name, cn, x, y, addr & 255,
             (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24, unique, buf);
    /* judged on the message only (the name part can be "*unknown*") */
    log_line(line, log_is_warning(buf));
}

void compress_ticks(void)
{
    int n;
    static unsigned char obuf[OBUFSIZE];

    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        if (!player[n].ticker_started) {
            continue;
        }
        player[n].end_tick(obuf, OBUFSIZE);
    }
}

void logrotate(int dummy)
{
    log_reopen_request(); /* the log code reopens it at the next line */
}

void leave(int dummy)
{
    if (!quit) {
        xlog("Got signal to terminate. Shutdown initiated...");
    } else {
        xlog("Alright, alright, I'm already terminating!");
    }

    quit = 1;
}

void tmplabcheck(int in)
{
    int cn;

    // carried by a player? (was "!(cn = ...) | !IS_SANEPLAYER(cn)", which read
    // cn unsequenced against the assignment; the assignment comes first now)
    cn = world.items[in].carried;
    if (!cn || !IS_SANEPLAYER(cn)) {
        return;
    }

    // player is inside a lab?
    if (world.chars[cn].temple_x != 512 && world.chars[cn].temple_x != 558 && world.chars[cn].temple_x != 813) {
        return;
    }

    god_take_from_char(in, cn);
    world.items[in].used = USE_EMPTY;

    chlog(cn, "Removed Lab Item %s", world.items[in].name);
}

/* everything between opening the listen socket and the game loop; shared
   by the server and the simulation (sim.c), in the original order */
void init_world(unsigned int seed, int write_pidfile)
{
    int n, pidfile;
    char pid_str[10];

    for (n = 1; n < MAXPLAYER; n++) {
        player[n].sock = 0;
        player[n].allocate();
        player[n].ltick = 0;
        player[n].rtick = 0;
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_ACTIVE) {
            plr_logout(n, 0, LO_SHUTDOWN);
        }
    }

    srand(seed);

    /* set up pid file */
    if (write_pidfile) {
        pidfile = open("server.pid", O_WRONLY | O_CREAT | O_TRUNC, 0664);
        if (pidfile != -1) {
            sprintf(pid_str, "%d\n", getpid());
            xwrite(pidfile, pid_str, strlen(pid_str));
            close(pidfile);
            chmod("server.pid", 0664);
        }
    }

    game().pathfinder.init();
    game().riddles.init();
    game().item_pool.init();
    game().names.load_names();
    game().names.load_words();
    storage().load_bans();
    reset_changed_items();

    // remove lab items from all players (leave this here for a while!)
    for (n = 1; n < MAXITEM; n++) {
        if (!world.items[n].used) {
            continue;
        }
        if (world.items[n].flags & IF_LABYDESTROY) {
            tmplabcheck(n);
        }
        if ((world.items[n].flags & IF_SOULSTONE) && world.items[n].max_damage == 0) {
            world.items[n].max_damage = 60000;
            xlog("Set %s (%d) max_damage to %d", world.items[n].name, n, world.items[n].max_damage);
        }
    }

    for (n = 1; n < MAXTCHARS; n++) {
        int x, y;

        if (!world.char_templates[n].used) {
            continue;
        }

        x = world.char_templates[n].data[NPD_RESTPOS] % MAPX;
        y = world.char_templates[n].data[NPD_RESTPOS] / MAPX;

        if (!x && !y) {
            continue;
        }

        if (abs(x - world.char_templates[n].x) + abs(y - world.char_templates[n].y) > 200) {
            xlog("RESET %d (%s): %d %d -> %d %d", n, world.char_templates[n].name, world.char_templates[n].x,
                 world.char_templates[n].y, x, y);
            world.char_templates[n].data[NPD_RESTPOS] = world.char_templates[n].x + world.char_templates[n].y * MAPX;
        }
    }

    world.globals->flags |= GF_DIRTY;

    game().motd.load();
}

/* opens the log. tee: write it to <file> (default server.log) and show it on
   the terminal (serve); else to <file> if given, or the terminal */
int log_open(const char *file, bool tee)
{
    if (!file && !tee) {
        logfp = stdout;
        return 0;
    }
    if (file) {
        log_path = file;
    }
    logfp = fopen(log_path, "a");
    if (!logfp) {
        fprintf(stderr, "merc-server: cannot open log %s: %s\n", log_path, strerror(errno));
        return -1;
    }
    log_echo = (int)(tee ? LogEcho::all : LogEcho::none);
    return 0;
}

/* everything every game command does before its job: banner, CPU speed
   (for the profiler), signals, settings, the world */
static int world_open(void)
{
    app().config.load("server.conf");
    log_configure(); /* log time format, rotation, console warnings: first, for every line */

    errno = 0;
    if (nice(5) == -1 && errno) {
        perror("nice");
    }

    xlog("Mercenaries of Astonia Server v%d.%02d.%02d", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);
    xlog("Copyright (C) 1997-2001 Daniel Brockhaus");

    game().profiler.measure_speed();

    // ignore the silly pipe errors:
    signal(SIGPIPE, SIG_IGN);

    signal(SIGHUP, logrotate);

    // shutdown gracefully if possible:
    signal(SIGQUIT, leave);
    signal(SIGINT, leave);
    signal(SIGTERM, leave);
    signal(SIGCHLD, SIG_IGN);

    game().profiler.clear();

    if (!storage_select() || !storage().open()) {
        xlog("Cannot open the world.");
        return -1;
    }

    game().visibility.init();
    return 0;
}

/* merc-server populate|remove|wipe|lights|skills */
int cmd_maintenance(MaintJob job, const char *log_file)
{
    if (log_open(log_file, false) || world_open()) {
        return 1;
    }

    switch (job) {
    case MaintJob::populate:
        populate();
        break;
    case MaintJob::remove:
        pop_remove();
        break;
    case MaintJob::wipe:
        pop_wipe();
        break;
    case MaintJob::lights:
        init_lights();
        break;
    case MaintJob::skills:
        pop_skill();
        break;
    }
    storage().close();
    return 0;
}

/* merc-server simulate: the game without network (sim.cpp) */
int cmd_simulate(const SimOptions &opt)
{
    if (log_open(opt.log_file, false) || world_open()) {
        return 1;
    }
    return sim_run(opt);
}

/* merc-server serve */
int cmd_serve(const ServeOptions &opt)
{
    Server net;

    /* the database holds one consistent moment (each snapshot is one
	   transaction), so after a crash the server just starts from the last
	   snapshot: no checkpoint restore, no refusal (--allow-dirty and
	   --restore-if-dirty are accepted and do nothing) */

    if (log_open(opt.log_file, true)) {
        return 1;
    }

    if (world_open()) {
        return 1;
    }
    if (world.globals->flags & GF_DIRTY) {
        xlog("The server was not shut down cleanly; the world is the database's last snapshot.");
    }

    if (!net.listen(opt.port)) {
        return 1;
    }

    init_world((unsigned int)time(NULL), 1);

    xlog("Entering game loop...");
    checkpoint_start();
    web_start(); /* the game runs on without it if its port is taken */
    console_start(opt.port);
    /* from here on the terminal is the console; the log is in the file */
    log_set_echo(log_warnings_wanted() ? LogEcho::warnings : LogEcho::none);

    game().run(net);
    web_stop();

    checkpoint_finish();
    world.globals->flags &= ~GF_DIRTY;
    storage().close();

    xlog("Server down (%d,%d)", game().visibility.hits(), game().visibility.misses());
    unlink("server.pid");
    console_finish();
    if (logfp != stdout) {
        fclose(logfp);
    }

    return 0;
}
