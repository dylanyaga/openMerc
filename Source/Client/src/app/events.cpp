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
 * What the platform tells the game (platform.h, the game_* functions): the
 * window's new size sets the canvas and the layout, everything else goes to
 * the screen that has the input.
 */
#include "core/compat.h"
#include "platform/platform.h"
#include "gfx/render.h"
#include "core/client.h"
#include "game/layout.h"
#include "app/app.h"
#include "app/client_root.h"
#include "app/screen.h"

/* the layout follows the window's size (whole-number scale); the setup
   screen is always 800x600 */
void game_window_resized(void)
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
