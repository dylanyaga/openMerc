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

#include "Common/pictures.h"
#include "Common/sprite_numbers.h"
#include "app/screen.h"
#include "app/setup_screen.h"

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

    /* the OS services, installed by the program's entry (platform_sdl.cpp's
       main) or by a test double before game_main */
    Socket *socket = nullptr;
    System *system = nullptr;
    Sound *sound = nullptr;
    Platform *platform = nullptr;
    Renderer *renderer = nullptr; /* what the game draws through */

    SetupScreen setup_screen;
    GameScreen game_screen;

    NumberedSprites sprites; /* the game's pictures (sprites_folder()), read at the start */

    int quit = 0;         /* leave the program (setup's Quit, the frame loop's end) */
    int init_done = 0;    /* engine() has set up: the mouse may act on the game */
    int game_started = 0; /* the game itself runs (after the setup screen) */

    /* the folder whose sprites/ the pictures are read from, with a '/' at the
       end (-d; empty: sprites_folder() looks for them). Last, so gcc's string-length checks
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

/* the number of a picture the client shows by itself, or of the one so many steps after it in its row */
inline int picture(Picture p, int step = 0)
{
    return app().sprites.after(app().sprites.number_of(std::string(name_of(p))), step);
}

#endif
