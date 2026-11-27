/*
 * The application: what every merc-server command shares, whether or not
 * it runs a game (the game's own state is Game, game.h). There is one
 * (app()); so far it holds the settings (Config), the log (Log), the
 * checkpoints (Checkpointer), the console (Console) and the web port
 * (WebServer, with the admin sessions); more of the application's
 * file-level state moves in step by step.
 */
#ifndef OPENMERC_APP_H
#define OPENMERC_APP_H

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
};

/* the one App */
extern App the_app;
inline App &app(void)
{
    return the_app;
}

#endif
