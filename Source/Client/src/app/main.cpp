/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include "platform/system.h"
#include "app/app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "platform/platform.h"
#include "platform/sound.h"
#include "app/setup_screen.h"
#include "app/window_store.h"
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/frame_loop.h"
#include "app/cmdline.h"
#include "app/client_root.h"

/* program entry, called by the platform backend */
int game_main(char *cmdline)
{
    char buf[2048];
    int tmp;

    if (parse_cmd(cmdline) < 0) {
        snprintf(buf, sizeof(buf), "Unknown command line: %s\n\n" CMDLINE_USAGE, cmdline);
        app().platform->message("Error", buf, 1);
        return 0;
    }

    srand((unsigned)time(NULL)); /* (the lot that draws a race, the flicker of the tiles) */

    /* one client at a time, except when playing on a local server */
    tmp = app().system->instance_check();
    if (tmp < 0 || (tmp == 1 && strcmp(app().server.host, "127.0.0.1"))) {
        app().platform->message("Error", "Another instance of " MNAME " is already running.", 1);
        return 0;
    }

    app().platform->window_create();

    client().settings.load();
    load_windows();
    client().world.start();

    if (std::string err; !app().sprites.load(std::string(app().data_dir) + "sprites", err)) {
        app().platform->message("No pictures", err.c_str(), 1);
        app().system->exit(1);
    }
    client().forms.read(app().sprites);

    /* the window and graphics come first: the setup screen is drawn in the
	   game window with the game's font (the old Win32 dialog came before) */
    if ((tmp = app().renderer->init(MODEX, MODEY)) != 0) {
        app().renderer->init_failure_text(tmp, buf, sizeof(buf));
        app().platform->message("No picture", buf, 1);
        app().system->exit(1);
    }

    app().setup_screen.run();
    if (app().quit) {
        app().system->exit(0);
    }

    /* setup screen in a window, the game fullscreen (Alt+Enter toggles) */
    app().platform->set_fullscreen(1);
    app().game_started = 1;
    game_window_resized(); /* the game's layout, for the window as it is now */

    app().sound->init();

    FrameLoop().run();

    app().renderer->deinit();

    client().settings.save();

    return 0;
}
