/*
 * The application: what every merc-server command shares, whether or not
 * it runs a game (the game's own state is Game, game.h). There is one
 * (app()); so far it holds the settings (Config), the log (Log) and the
 * checkpoints (Checkpointer); more of the application's file-level state
 * (the console, the web port) moves in step by step.
 */
#ifndef OPENMERC_APP_H
#define OPENMERC_APP_H

#include "app/config.h"
#include "app/log.h"
#include "storage/checkpoint.h"

class App {
  public:
    Config config;
    Log log;
    Checkpointer checkpoints; /* after log: its writer logs while the destructor waits */
};

/* the one App */
extern App the_app;
inline App &app(void)
{
    return the_app;
}

#endif
