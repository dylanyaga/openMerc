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
 * The client's infrastructure: what the program needs whatever screen it
 * shows (the game's own state is Client, app/client_root.h). There is one
 * (app()); it holds the server to connect to and the program's life cycle.
 */
#ifndef OPENMERC_CLIENT_APP_H
#define OPENMERC_CLIENT_APP_H

#include "app/setup_state.h"
#include "app/screen.h"

/* the server to connect to: built in (make SERVER=host[:port], set by the
   constructor in cmdline.cpp, the one file the Makefile passes it to),
   overridden by -h/-p (parse_cmd) */
class Socket;
class System;
class Sound;
class Platform;
class Renderer;

struct ServerAddress {
    char host[84];
    int port;

    ServerAddress(void);
};

class App {
  public:
    ServerAddress server;

    int gpu = 0;    /* -g / -s as parsed (main() picks the renderer from the arguments itself) */
    int tricky = 0; /* -t, the original's "tricky" display flag (nothing reads it) */

    /* the OS services, installed by the program's entry (platform_sdl.cpp's
       main) or by a test double before game_main */
    Socket *socket = nullptr;
    System *system = nullptr;
    Sound *sound = nullptr;
    Platform *platform = nullptr;
    Renderer *renderer = nullptr;          /* what the game draws through */
    Renderer *fallback_renderer = nullptr; /* used when the GPU renderer cannot start (software) */

    SetupState setup; /* the setup screen's own state */
    SetupScreen setup_screen;
    GameScreen game_screen;

    int quit = 0;         /* leave the program (setup's Quit, the frame loop's end) */
    int init_done = 0;    /* engine() has set up: the mouse may act on the game */
    int game_started = 0; /* the game itself runs (after the setup screen) */

    /* the game folder the graphics are read from, with a '/' at the end
       (-d; empty = the current folder). Last, so gcc's string-length checks
       bound it by the object's end */
    char data_dir[256] = "";

    /* the one App (app()) replaced by a new one, as at the start of the
       process (the unit tests start a case from it) */
    static void reset(void);
};

extern App the_app;

inline App &app(void)
{
    return the_app;
}

#endif
