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
 * The application: what every merc-server command shares, whether or not
 * it runs a game (the game's own state is Game, game.h). There is one
 * (app()); so far it holds the settings (Config), the log (Log), the
 * checkpoints (Checkpointer), the console (Console) and the web port
 * (WebServer), and whether the program has been
 * asked to quit.
 */
#ifndef OPENMERC_APP_H
#define OPENMERC_APP_H

#include <csignal>

#include "app/config.h"
#include "app/log.h"
#include "storage/checkpoint.h"
#include "app/console.h"
#include "web/web.h"

class App {
  public:
    Config config;
    Log log;
    Checkpointer checkpoints; /* after log: its writer logs while the destructor waits */
    Console console;
    WebServer web; /* after log: stopping it logs */

    /* SIGINT/SIGTERM, the console's shutdown and the end of a simulation
       ask the game loop to leave */
    void request_quit(void)
    {
        quit = 1;
    }
    /* the same, from a signal handler: it may do nothing but set flags */
    void quit_on_signal(void)
    {
        signalled = 1;
        quit = 1;
    }
    bool quitting(void) const
    {
        return quit;
    }
    bool quit_by_signal(void) const
    {
        return signalled;
    }

    /* the one App (app()) replaced by a new one, as at the start of the
       process: no settings, no log open, no console sessions (the tests
       start each case from it). Nothing may be running (web, checkpoint). */
    static void reset(void);

  private:
    volatile sig_atomic_t quit = 0;
    volatile sig_atomic_t signalled = 0;
};

/* the one App */
extern App the_app;
inline App &app(void)
{
    return the_app;
}

#endif
