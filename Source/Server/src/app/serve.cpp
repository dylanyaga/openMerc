/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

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
#include "net/connection.h"
#include "storage/storage.h"
#include "app/app.h"
#include "app/cli.h"
#include "core/world.h"
#include "app/console.h"
#include "net/netserver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "app/serve.h"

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

static void logrotate(int dummy)
{
    app().log.request_reopen(); /* the log code reopens it at the next line */
}

static void leave(int dummy)
{
    app().quit_on_signal(); /* the game loop logs it: the thread stopped here may be writing a log line */
}

void quit_on_signals(void)
{
    signal(SIGQUIT, leave);
    signal(SIGINT, leave);
    signal(SIGTERM, leave);
}

static void tmplabcheck(int in)
{
    int cn;

    // carried by a player? (was "!(cn = ...) | !(Character(cn).sane() && Character(cn).is_player())", which read
    // cn unsequenced against the assignment; the assignment comes first now)
    cn = Item(in)->carried;
    if (!cn || !(Character(cn).sane() && Character(cn).is_player())) {
        return;
    }

    // player is inside a lab?
    if (Character(cn)->temple_x != 512 && Character(cn)->temple_x != 558 && Character(cn)->temple_x != 813) {
        return;
    }

    Character(cn).release(Item(in));
    Item(in)->used = USE_EMPTY;

    chlog(cn, "Removed Lab Item %s", Item(in)->name);
}

/* server.pid: how the other commands know that a server runs on this world (running_server_pid) */
static void write_pid_file(void)
{
    FILE *f = fopen("server.pid", "w");
    const bool written = f && fprintf(f, "%d\n", getpid()) > 0;

    if ((f && fclose(f)) || !written) {
        xlog("WARNING: cannot write server.pid: %s; the other merc-server commands will not see that this server runs",
             strerror(errno));
        return;
    }
    chmod("server.pid", 0664);
}

/* everything between opening the listen socket and the game loop; shared
   by the server and the simulation (sim.c), in the original order */
void init_world(unsigned int seed, int write_pidfile)
{
    int n;

    for (n = 1; n < MAXPLAYER; n++) {
        game().net.connection(n).sock = 0;
        game().net.connection(n).allocate();
        game().net.connection(n).ltick = 0;
        game().net.connection(n).rtick = 0;
    }

    for (Character co : Character::all()) {
        if (co->used == USE_ACTIVE) {
            game().login.log_out(co, 0, LO_SHUTDOWN);
        }
    }

    srand(seed);

    if (write_pidfile) {
        write_pid_file();
    }

    game().pathfinder.init();
    game().riddles.init();
    game().item_pool.init();
    game().names.load_names();
    game().names.load_words();
    storage().load_bans();
    game().populator.reset_changed_items();

    // remove lab items from all players (leave this here for a while!)
    for (Item it : Item::all()) {
        if (it->flags & IF_LABYDESTROY) {
            tmplabcheck(it.nr());
        }
        if ((it->flags & IF_SOULSTONE) && it->max_damage == 0) {
            it->max_damage = 60000;
            xlog("Set %s (%d) max_damage to %d", it->name, it.nr(), it->max_damage);
        }
    }

    for (n = 1; n < MAXTCHARS; n++) {
        int x, y;

        if (!CharTemplate(n)->used) {
            continue;
        }

        x = CharTemplate(n)->npc.rest_pos % MAPX;
        y = CharTemplate(n)->npc.rest_pos / MAPX;

        if (!x && !y) {
            continue;
        }

        if (abs(x - CharTemplate(n)->x) + abs(y - CharTemplate(n)->y) > 200) {
            xlog("RESET %d (%s): %d %d -> %d %d", n, CharTemplate(n)->name, CharTemplate(n)->x, CharTemplate(n)->y, x,
                 y);
            CharTemplate(n)->npc.rest_pos = XY2M(CharTemplate(n)->x, CharTemplate(n)->y);
        }
    }

    globals()->flags |= GF_DIRTY;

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
    return storage().close() ? 0 : 1;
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

    quit_on_signals();
    if (world_open()) {
        return 1;
    }
    if (globals()->flags & GF_DIRTY) {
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
    app().log.echo_for_console();

    game().run();
    app().web.stop();

    app().checkpoints.finish();
    globals()->flags &= ~GF_DIRTY;
    const bool saved = storage().close();

    xlog("Server down (%d,%d)", game().visibility.hits(), game().visibility.misses());
    unlink("server.pid");
    app().console.finish();
    app().log.close();
    game().net.close_listener();

    return saved ? 0 : 1;
}
