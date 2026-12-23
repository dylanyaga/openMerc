/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The server log's lines (game_log.h); moved here from serve.cpp. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "net/connection.h"
#include "app/app.h"
#include "app/game.h"
#include "app/game_log.h"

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

    nr = Character(cn)->connection;
    if (nr < 1 || nr >= MAXPLAYER) {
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

    name = Character(cn)->name;

    if ((co = Character(cn)->any.usurped_by) && Character(co).sane() && Character(co).is_player()) {
        usurp = Character(co)->name;
    }

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);

    snprintf(line, sizeof(line), "%s %s%s%s(%d at %d,%d from %d.%d.%d.%d, ID=%lld): %s", name, usurp ? "[" : "",
             usurp ? usurp : "", usurp ? "] " : "", cn, Character(cn)->x, Character(cn)->y, addr & 255,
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
    if (Character(cn)->connection != nr) {
        cn = 0;
    }
    if (cn) {
        name = Character(cn)->name;
        x = Character(cn)->x;
        y = Character(cn)->y;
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
