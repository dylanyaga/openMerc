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
#include "app/app.h"
#include "app/cli.h"
#include "core/world.h"
#include "app/console.h"
#include "net/netserver.h"
#include "app/game.h"

/* disembodied server log */
void xlog(const char *format, ...)
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);

    /* server messages; the console's own "Console: ..." lines carry typed text */
    app().log.line(buf, Log::is_warning(buf) && strncmp(buf, "Console:", 8));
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
    if (game().net.connection(nr).usnr != (unsigned int)cn) {
        nr = 0;
    }
    if (nr) {
        addr = game().net.connection(nr).addr;
        unique = game().net.connection(nr).unique;
    } else {
        addr = 0;
        unique = 0;
    }

    name = world.chars[cn].name;

    if ((co = world.chars[cn].data[CHD_USURP]) && Character(co).sane() && Character(co).is_player()) {
        usurp = world.chars[co].name;
    }

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);

    snprintf(line, sizeof(line), "%s %s%s%s(%d at %d,%d from %d.%d.%d.%d, ID=%lld): %s", name, usurp ? "[" : "",
             usurp ? usurp : "", usurp ? "] " : "", cn, world.chars[cn].x, world.chars[cn].y, addr & 255,
             (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24, unique, buf);
    /* character lines often hold what players typed: only explicit panics */
    app().log.line(line, strncmp(buf, "PANIC", 5) == 0);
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

    cn = game().net.connection(nr).usnr;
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

    addr = game().net.connection(nr).addr;
    unique = game().net.connection(nr).unique;

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);

    snprintf(line, sizeof(line), "%s (%d at %d,%d from %d.%d.%d.%d, ID=%lld): %s", name, cn, x, y, addr & 255,
             (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24, unique, buf);
    /* judged on the message only (the name part can be "*unknown*") */
    app().log.line(line, Log::is_warning(buf));
}

void compress_ticks(void)
{
    int n;
    static unsigned char obuf[OBUFSIZE];

    for (n = 1; n < MAXPLAYER; n++) {
        if (!game().net.connection(n).sock) {
            continue;
        }
        if (!game().net.connection(n).ticker_started) {
            continue;
        }
        game().net.connection(n).end_tick(obuf, OBUFSIZE);
    }
}

void logrotate(int dummy)
{
    app().log.request_reopen(); /* the log code reopens it at the next line */
}

void leave(int dummy)
{
    if (!app().quitting()) {
        xlog("Got signal to terminate. Shutdown initiated...");
    } else {
        xlog("Alright, alright, I'm already terminating!");
    }

    app().request_quit();
}

void tmplabcheck(int in)
{
    int cn;

    // carried by a player? (was "!(cn = ...) | !(Character(cn).sane() && Character(cn).is_player())", which read
    // cn unsequenced against the assignment; the assignment comes first now)
    cn = world.items[in].carried;
    if (!cn || !(Character(cn).sane() && Character(cn).is_player())) {
        return;
    }

    // player is inside a lab?
    if (world.chars[cn].temple_x != 512 && world.chars[cn].temple_x != 558 && world.chars[cn].temple_x != 813) {
        return;
    }

    Character(cn).release(Item(in));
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
        game().net.connection(n).sock = 0;
        game().net.connection(n).allocate();
        game().net.connection(n).ltick = 0;
        game().net.connection(n).rtick = 0;
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_ACTIVE) {
            game().login.log_out(Character(n), 0, LO_SHUTDOWN);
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
    game().populator.reset_changed_items();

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

/* everything every game command does before its job: banner, CPU speed
   (for the profiler), signals, settings, the world */
static int world_open(void)
{
    app().config.load("server.conf");
    app().log.configure(); /* log time format, rotation, console warnings: first, for every line */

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
    if (app().log.open(log_file, false) || world_open()) {
        return 1;
    }

    switch (job) {
    case MaintJob::populate:
        game().populator.populate();
        break;
    case MaintJob::remove:
        game().populator.remove();
        break;
    case MaintJob::wipe:
        game().populator.wipe();
        break;
    case MaintJob::lights:
        game().populator.init_lights();
        break;
    case MaintJob::skills:
        game().populator.update_skills();
        break;
    }
    storage().close();
    return 0;
}

/* merc-server simulate: the game without network (sim.cpp) */
int cmd_simulate(const SimOptions &opt)
{
    if (app().log.open(opt.log_file, false) || world_open()) {
        return 1;
    }
    return sim_run(opt);
}

/* merc-server serve */
int cmd_serve(const ServeOptions &opt)
{
    /* the database holds one consistent moment (each snapshot is one
	   transaction), so after a crash the server just starts from the last
	   snapshot: no checkpoint restore, no refusal (--allow-dirty and
	   --restore-if-dirty are accepted and do nothing) */

    if (app().log.open(opt.log_file, true)) {
        return 1;
    }

    if (world_open()) {
        return 1;
    }
    if (world.globals->flags & GF_DIRTY) {
        xlog("The server was not shut down cleanly; the world is the database's last snapshot.");
    }

    if (!game().net.listen(opt.port)) {
        return 1;
    }

    init_world((unsigned int)time(NULL), 1);

    xlog("Entering game loop...");
    app().checkpoints.start();
    app().web.start(); /* the game runs on without it if its port is taken */
    app().console.start(opt.port);
    /* from here on the terminal is the console; the log is in the file */
    app().log.set_echo(app().log.warnings_wanted() ? LogEcho::warnings : LogEcho::none);

    game().run();
    app().web.stop();

    app().checkpoints.finish();
    world.globals->flags &= ~GF_DIRTY;
    storage().close();

    xlog("Server down (%d,%d)", game().visibility.hits(), game().visibility.misses());
    unlink("server.pid");
    app().console.finish();
    app().log.close();
    game().net.close_listener();

    return 0;
}
