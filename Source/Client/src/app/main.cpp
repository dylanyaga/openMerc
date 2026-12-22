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
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#include "platform/platform.h"
#include "app/app.h"
#include "platform/sound.h"
#include "app/setup_screen.h"
#include "app/window_store.h"
#include "gfx/render.h"
#include "gfx/gpu_renderer.h"
#include "core/common.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/frame_loop.h"
#include "app/cmdline.h"
#include "app/client_root.h"

/* the layout follows the window's size (whole-number scale); the setup
   screen is always 800x600 */
static void apply_layout(void)
{
    int ww, wh, cw, ch;

    if (!app().game_started) {
        return;
    }
    if (app().setup_screen.active()) {
        app().platform->window_min_size(0, 0);
        if (app().renderer->width() != MODEX || app().renderer->height() != MODEY) {
            app().renderer->resize(MODEX, MODEY, 0);
            client().screen.inv_pos = client().screen.skill_pos = 0;
        }
        return;
    }
    app().platform->window_min_size(UI_MIN_W, UI_MIN_H);
    app().platform->window_pixels(&ww, &wh);
    ui_canvas_for_window(ww, wh, &cw, &ch);
    if (cw == app().renderer->width() && ch == app().renderer->height()) {
        return;
    }
    if (app().renderer->resize(cw, ch, 1) == 0) {
        layout_modern(cw, ch);
        client().screen.inv_pos = client().screen.skill_pos = 0;
    }
}

void game_window_resized(void)
{
    apply_layout();
}

/* the platform's events go to the screen that has the input */
void game_key_down(int vk)
{
    current_screen().key_down(vk);
}

void game_char(int c)
{
    current_screen().character(c);
}

void game_mouse_wheel(int dir)
{
    current_screen().wheel(dir);
}

void game_mouse(int x, int y, int state)
{
    current_screen().mouse(x, y, state);
}

void game_close_request(void)
{
    current_screen().close_request();
}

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

    /* the window and graphics come first: the setup screen is drawn in the
	   game window with the game's font (the old Win32 dialog came before) */
    if ((tmp = start_renderer(MODEX, MODEY, buf, sizeof(buf))) != 0) {
        app().platform->message("Display init failed.", buf, 1);
        app().system->exit(1);
    }

    app().renderer->init_sprites();

    app().setup_screen.run();
    if (app().quit) {
        app().system->exit(0);
    }

    /* setup screen in a window, the game fullscreen (Alt+Enter toggles) */
    app().platform->set_fullscreen(1);
    app().game_started = 1;
    apply_layout();

    app().sound->init();

    FrameLoop().run();

    app().renderer->deinit();

    client().settings.save();

    return 0;
}
