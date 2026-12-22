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
#include "platform/keys.h"
#include "platform/sound.h"
#include "app/setup_screen.h"
#include "app/window_store.h"
#include "app/screen.h"
#include "gfx/render.h"
#include "gfx/smooth.h"
#include "gfx/gpu_renderer.h"
#include "core/common.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/purse.h"
#include "game/frame_loop.h"
#include "game/log_scroll.h"
#include "game/mouse.h"
#include "game/panel.h"
#include "app/cmdline.h"
#include "app/client_root.h"

/* ---- input handlers, called by the platform layer (platform.h) ---- */

/* F1..F12: with Shift or Ctrl the user buttons, alone the game's switches */
static void function_key(int n)
{
    Settings &set = client().settings;

    switch (n) {
    case 1:
        client().commands.mode(2);
        break;
    case 2:
        client().commands.mode(1);
        break;
    case 3:
        client().commands.mode(0);
        break;
    case 4:
        set.pdata.show_proz = !set.pdata.show_proz;
        break;
    case 5:
        set.do_alpha = (set.do_alpha + 1) % 3;
        app().renderer->invalidate_alpha();
        break;
    case 6:
        set.pdata.hide = !set.pdata.hide;
        break;
    case 7:
        set.pdata.show_names = !set.pdata.show_names;
        break;
    case 9:
        app().renderer->savescreen();
        break;
    case 10:
        app().renderer->cycle_gamma();
        break;
    case 11:
        xlog(2, " ");
        xlog(2, "Client Version %d.%02d.%02d", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);
        xlog(2, "Server Version %d.%02d.%02d", client().net.ser_ver >> 16, (client().net.ser_ver >> 8) & 255,
             client().net.ser_ver & 255);
        xlog(2, "Skip=%d%% Idle=%d%%", client().frames.pskip, client().frames.pidle);
        app().renderer->log_stats();
        break;
    case 12:
        cmd_exit();
        break;
    }
}

void GameScreen::key_down(int vk)
{
    Chat &chat = client().chat;

    if (const Panel *modal = modal_panel()) {
        modal->key(vk);
        if (vk != VK_ESCAPE) {
            return;
        }
    }
    if (vk >= VK_F1 && vk < VK_F1 + 12) {
        const int n = vk - VK_F1 + 1;

        if (app().platform->key_down(VK_SHIFT) || app().platform->key_down(VK_CONTROL)) {
            button_command(15 + n); /* the user buttons are 16..27 */
        } else {
            function_key(n);
        }
        return;
    }
    if (chat.edit_key(vk)) {
        return;
    }
    switch (vk) {
    case VK_ESCAPE: /* the panic key: whatever keeps the player from the character stops */
        client().commands.reset();
        client().world.show_shop = 0;
        client().screen.noshop = QSIZE * 12;
        client().input.xmove = 0;
        chat.close();
        break;
    case VK_PRIOR: /* up to the oldest line kept */
        if (chat.logstart < log_scroll_max()) {
            chat.scroll(client().layout.log_lines / 2);
        }
        break;
    case VK_NEXT:
        if (chat.logstart > 0) {
            chat.scroll(-(client().layout.log_lines / 2));
        }
        break;
    }
}

void GameScreen::character(int c)
{
    Chat &chat = client().chat;

    if (const Panel *modal = modal_panel()) {
        modal->character(c);
    } else if (c != VK_RETURN) {
        if (chat.chat_open) {
            chat.type(c);
        }
    } else if (chat.chat_open) {
        chat.send();
    } else {
        if (client().layout.windows[W_CHAT].closed) { /* a closed Chat window comes back: typing must be seen */
            ui_set_closed(W_CHAT, false);
        }
        chat.open();
    }
}

/* the mouse wheel: over the minimap it zooms; over the backpack and the skills it scrolls them; over the chat it scrolls the chat's history (as Page
   Up/Down), dir 1 = back */
void GameScreen::wheel(int dir)
{
    if (ui_inside(UI_MINIMAP, client().input.mx, client().input.my)) {
        client().layout.map_iso_zoom = max(1, min(8, client().layout.map_iso_zoom + dir)); /* wheel up: closer */
        return;
    }
    if (ui_inside(UI_INV, client().input.mx, client().input.my)) { /* a backpack that shows fewer than its 40 slots */
        scroll_backpack(-dir);
        return;
    }
    if (ui_inside(UI_STATS, client().input.mx, client().input.my)) { /* a skill list longer than its window */
        scroll_skills(-dir);
        return;
    }
    if (renderer_can_zoom() && ui_in_world(client().input.mx, client().input.my)) {
        client().layout.world_zoom = ui_next_zoom(client().layout.world_zoom, dir); /* wheel up: closer */
        return;
    }
    if (!ui_inside(UI_LOG, client().input.mx, client().input.my)) {
        return;
    }
    client().chat.scroll(dir * 3);
}

void GameScreen::mouse(int x, int y, int state)
{
    ::mouse(x, y, state);
    if (client().layout.dirty && !client().layout.drag.mode) { /* a window was moved, sized or locked */
        client().layout.dirty = false;
        save_windows();
    }
    if (state == MS_MOVE) {
        client().input.mx = x;
        client().input.my = y;
    }
}

/* the layout follows the window's size (whole-number scale); the setup
   screen is always 800x600 */
static void apply_layout(void)
{
    int ww, wh, cw, ch;

    if (!app().game_started) {
        return;
    }
    if (setup_active()) {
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

void GameScreen::close_request(void)
{
    cmd_exit();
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
    init_engine();

    /* the window and graphics come first: the setup screen is drawn in the
	   game window with the game's font (the old Win32 dialog came before) */
    if ((tmp = start_renderer(MODEX, MODEY, buf, sizeof(buf))) != 0) {
        app().platform->message("Display init failed.", buf, 1);
        app().system->exit(1);
    }

    app().renderer->init_sprites();

    options();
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
