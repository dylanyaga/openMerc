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
#pragma hdrstop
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
#include "game/panel.h"
#include "app/cmdline.h"
#include "app/client_root.h"
//#include "minilzo.h"

void engine(void);

#define xisalpha(a) (((a) == '#') || (isalpha(a)))

void complete_word(void)
{
    int n = 0, z, pos;
    char buf[40];

    if (client().chat.cur_pos < 1) {
        return;
    }

    for (z = client().chat.cur_pos - 1; z >= 0; z--) {
        if (!xisalpha(client().chat.input[z])) {
            z++;
            break;
        }
    }
    if (z < 0) {
        z = 0;
    }
    while (z < client().chat.cur_pos && n < 39) {
        buf[n++] = client().chat.input[z++];
    }
    buf[n] = 0;

    if (n < 1) {
        return;
    }

    for (z = client().chat.tabstart; z < MWORD; z++) {
        if (!strncmp(buf, client().settings.words[z], n) && strlen(client().settings.words[z]) > (unsigned)n) {
            pos = client().chat.cur_pos;
            while (pos < 115 && client().settings.words[z][n]) {
                client().chat.input[pos++] = client().settings.words[z][n++];
            }
            if (pos < 115) {
                client().chat.input[pos++] = ' ';
            }
            client().chat.in_len = pos;
            client().chat.tabmode = 1;
            client().chat.tabstart = z + 1;
            return;
        }
    }
    client().chat.tabmode = 0;
    client().chat.tabstart = 0;
    client().chat.in_len = client().chat.cur_pos;
}

void add_word(char *buf)
{
    int n;

    for (n = 0; n < MWORD - 1; n++) {
        if (!strcmp(client().settings.words[n], buf)) {
            break;
        }
    }

    memmove(client().settings.words[1], client().settings.words[0], n * 40);
    memcpy(client().settings.words[0], buf, 40);
}

void add_words(void)
{
    char buf[40];
    int z1 = 0, z2;

    while (client().chat.input[z1]) {
        z2 = 0;
        while (xisalpha(client().chat.input[z1]) && z2 < 39) {
            buf[z2++] = client().chat.input[z1++];
        }
        buf[z2] = 0;
        add_word(buf);
        while (client().chat.input[z1] && !xisalpha(client().chat.input[z1])) {
            z1++;
        }
    }
}

/* the system information goes to the chat as lines */
static void say_line(char *text)
{
    client().commands.say(text);
}

/* ---- input handlers, called by the platform layer (platform.h) ---- */

/* the chat line's editing keys (Backspace, arrows, history, Tab...) work when
   the line takes typing: after Enter */
static bool chat_line_open(void)
{
    return client().chat.chat_open;
}

void GameScreen::key_down(int vk)
{
    int keys;

    if (const Panel *modal = modal_panel()) {
        modal->key(vk);
        if (vk != 27) {
            return;
        }
    }

    keys = 0;
    if (app().platform->key_down(VK_SHIFT)) {
        keys |= 1;
    }
    if (app().platform->key_down(VK_CONTROL)) {
        keys |= 2;
    }

    switch (vk) {
    case 27: /* ESC: the panic key: whatever keeps the player from the character stops */
        client().commands.reset();
        client().world.show_shop = 0;
        client().screen.noshop = QSIZE * 12;
        client().input.xmove = 0;
        client().chat.chat_open = 0; /* the chat line closes and forgets what was typed */
        client().chat.in_len = client().chat.cur_pos = client().chat.view_pos = 0;
        client().chat.input[0] = 0;
        client().chat.hist_nr = 0;
        client().chat.tabmode = client().chat.tabstart = 0;
        client().chat.logstart = 0; /* the chat shows its newest lines again */
        client().chat.logtimer = 0;
        break; //ESC
    case 'p':
        if (keys) {
            button_command(16);
        } else {
            client().commands.mode(2);
        }
        break; //F1
    case 'q':
        if (keys) {
            button_command(17);
        } else {
            client().commands.mode(1);
        }
        break; //F2
    case 'r':
        if (keys) {
            button_command(18);
        } else {
            client().commands.mode(0);
        }
        break; //F3
    case 's':
        if (keys) {
            button_command(19);
        } else {
            client().settings.pdata.show_proz = 1 - client().settings.pdata.show_proz;
        }
        break; //F4
    case 't':
        if (keys) {
            button_command(20); //F5
        } else {
            client().settings.do_alpha++;
        }
        if (client().settings.do_alpha == 3) {
            client().settings.do_alpha = 0;
        }
        app().renderer->invalidate_alpha();
        break;
    case 'u':
        if (keys) {
            button_command(21);
        } else {
            client().settings.pdata.hide = 1 - client().settings.pdata.hide;
        }
        break; //F6
    case 'v':
        if (keys) {
            button_command(22);
        } else {
            client().settings.pdata.show_names = 1 - client().settings.pdata.show_names;
        }
        break; //F7
    case 'w':
        if (keys) {
            button_command(23);
        }
        break; //F8
    case 'x':
        if (keys) {
            button_command(24);
        } else {
            app().renderer->savescreen();
        }
        break; //F9
    case 'y':
        if (keys) {
            button_command(25);
        } else {
            app().renderer->cycle_gamma();
        }
        break; // F10
    case 'z':
        if (keys) {
            button_command(26);
        } else {
            xlog(2, " "); //F11
            xlog(2, "Client Version %d.%02d.%02d", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);
            xlog(2, "Server Version %d.%02d.%02d", client().net.ser_ver >> 16, (client().net.ser_ver >> 8) & 255,
                 client().net.ser_ver & 255);
            xlog(2, "Skip=%d%% Idle=%d%%", client().frames.pskip, client().frames.pidle);
            app().renderer->log_stats();
        }
        break;

    case '{':
        if (keys) {
            button_command(27);
        } else {
            cmd_exit();
        }
        break; //F12

    // text editor: the chat line takes these only once Enter has opened it
    case 9:
        if (!chat_line_open()) {
            break;
        }
        complete_word();
        break;

    case 8:
        if (!chat_line_open()) {
            break;
        }
        if (client().chat.cur_pos && client().chat.in_len) //BACKSPACE
        {
            if (client().chat.tabmode) {
                client().chat.in_len = client().chat.cur_pos;
                client().chat.tabmode = 0;
                client().chat.tabstart = 0;
            }
            if (client().chat.cur_pos > client().chat.in_len) {
                client().chat.cur_pos = client().chat.in_len;
            }
            memmove(client().chat.input + client().chat.cur_pos - 1, client().chat.input + client().chat.cur_pos,
                    120 - client().chat.cur_pos);
            client().chat.in_len--;
            client().chat.cur_pos--;
        }
        break;
    case 46:
        if (!chat_line_open()) {
            break;
        }
        if (client().chat.in_len) // DEL
        {
            if (client().chat.tabmode) {
                client().chat.in_len = client().chat.cur_pos;
                client().chat.tabmode = 0;
                client().chat.tabstart = 0;
            } else {
                memmove(client().chat.input + client().chat.cur_pos, client().chat.input + client().chat.cur_pos + 1,
                        120 - client().chat.cur_pos);
                client().chat.in_len--;
            }
        }
        break;
    case 33:
        if (client().chat.logstart < log_scroll_max()) { /* up to the oldest line kept */
            client().chat.logstart = min(log_scroll_max(), client().chat.logstart + client().layout.log_lines / 2);
            client().chat.logtimer = TICKS * 30;
        }
        break;
    case 34:
        if (client().chat.logstart > 0) {
            client().chat.logstart -= client().layout.log_lines / 2;
            client().chat.logtimer = TICKS * 30;
        }
        break;
    case 36:
        if (!chat_line_open()) {
            break;
        }
        client().chat.cur_pos = 0;
        client().chat.tabmode = 0;
        client().chat.tabstart = 0;
        break; // HOME
    case 35:
        if (!chat_line_open()) {
            break;
        }
        client().chat.cur_pos = client().chat.in_len;
        client().chat.tabmode = 0;
        client().chat.tabstart = 0;
        break; // END
    case 37:
        if (!chat_line_open()) {
            break;
        }
        if (client().chat.cur_pos) {
            client().chat.cur_pos--;
        }
        client().chat.tabmode = 0;
        client().chat.tabstart = 0;
        break;
    case 39:
        if (!chat_line_open()) {
            break;
        }
        if (client().chat.cur_pos < 115) {
            client().chat.cur_pos++;
        }
        client().chat.tabmode = 0;
        client().chat.tabstart = 0;
        break;
    case 38:
        if (!chat_line_open()) {
            break;
        }
        if (client().chat.hist_nr < 19) {
            memcpy(client().settings.history[client().chat.hist_nr], client().chat.input, 128);
            client().settings.hist_len[client().chat.hist_nr] = client().chat.in_len;
            client().chat.hist_nr++;

            memcpy(client().chat.input, client().settings.history[client().chat.hist_nr], 128);
            client().chat.in_len = client().chat.cur_pos = client().settings.hist_len[client().chat.hist_nr];

            client().chat.tabmode = 0;
            client().chat.tabstart = 0;
        }
        break;
    case 40:
        if (!chat_line_open()) {
            break;
        }
        if (client().chat.hist_nr > 0) {
            memcpy(client().settings.history[client().chat.hist_nr], client().chat.input, 128);
            client().settings.hist_len[client().chat.hist_nr] = client().chat.in_len;

            client().chat.hist_nr--;

            memcpy(client().chat.input, client().settings.history[client().chat.hist_nr], 128);
            client().chat.in_len = client().chat.cur_pos = client().settings.hist_len[client().chat.hist_nr];

            client().chat.tabmode = 0;
            client().chat.tabstart = 0;
        }
        break;
        /*           default:          xlog(3,"key=%d",vk);
               break;*/
    }
}

void GameScreen::character(int c)
{
    if (const Panel *modal = modal_panel()) {
        modal->character(c);
        return;
    }
    if (!client().chat.chat_open) { /* Enter opens the chat line first */
        if (c == 13) {
            if (client().layout.windows[W_CHAT].closed) { /* a closed Chat window comes back: typing must be seen */
                ui_set_closed(W_CHAT, false);
            }
            client().chat.chat_open = 1;
        }
        return;
    }

    switch (c) {
    case 13:
        client().chat.chat_open = 0; /* sent (or nothing to send): the next Enter opens it again */
        if (client().chat.in_len == 0) {
            break;
        }

        if (client().chat.tabmode) {
            client().chat.tabmode = 0;
            client().chat.tabstart = 0;
            client().chat.in_len--;
        }

        memmove(client().settings.history[2], client().settings.history[1], 18 * 128);
        memmove(&client().settings.hist_len[2], &client().settings.hist_len[1], sizeof(int) * 18);

        memcpy(client().settings.history[1], client().chat.input, 128);
        client().settings.hist_len[1] = client().chat.in_len;

        client().chat.input[client().chat.in_len] = 0;
        client().chat.in_len = 0;
        client().chat.cur_pos = 0;
        client().chat.view_pos = 0;
        client().chat.hist_nr = 0;

        add_words();

        client().commands.say(client().chat.input);

        break;

    default:
        if (c > 31 && c < 128 && client().chat.in_len < 115) {
            if (client().chat.tabmode) {
                if (!isalnum((char)c)) {
                    client().chat.in_len--;
                }
                client().chat.cur_pos = client().chat.in_len;
                client().chat.tabmode = 0;
                client().chat.tabstart = 0;
            }
            if (client().chat.cur_pos > client().chat.in_len) {
                client().chat.cur_pos = client().chat.in_len;
            }
            memmove(client().chat.input + client().chat.cur_pos + 1, client().chat.input + client().chat.cur_pos,
                    120 - client().chat.cur_pos);
            client().chat.input[client().chat.cur_pos] = (char)c;
            client().chat.in_len++;
            client().chat.cur_pos++;
        }
        break;
    }
}

/* the mouse wheel: over the minimap it zooms; over the chat it scrolls the chat's history (as Page
   Up/Down), dir 1 = back */
void GameScreen::wheel(int dir)
{
    if (ui_inside(UI_MINIMAP, client().input.mx, client().input.my)) {
        client().layout.map_iso_zoom = max(1, min(8, client().layout.map_iso_zoom + dir)); /* wheel up: closer */
        return;
    }
    if (ui_inside(UI_INV, client().input.mx, client().input.my)) { /* a backpack that shows fewer than its 40 slots */
        const int shown = client().layout.inv_cols * client().layout.inv_rows;

        if (shown < UI_INV_SLOTS) {
            int pos = (int)client().screen.inv_pos - dir * client().layout.inv_cols; /* wheel up: back */

            client().screen.inv_pos = (unsigned)max(0, min(UI_INV_SLOTS - shown, pos));
        }
        return;
    }
    if (renderer_can_zoom() && ui_in_world(client().input.mx, client().input.my)) {
        client().layout.world_zoom = ui_next_zoom(client().layout.world_zoom, dir); /* wheel up: closer */
        return;
    }
    if (!ui_inside(UI_LOG, client().input.mx, client().input.my)) {
        return;
    }
    client().chat.logstart = max(0, min(log_scroll_max(), client().chat.logstart + dir * 3));
    client().chat.logtimer = TICKS * 30;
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

/* window close button: same as leaving from the game (tavern rules apply) */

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

    /* reported to the server once logged in, as before */
    sprintf(buf, "|R=%04X, G=%04X, B=%04X, RGBM=%d", RED, GREEN, BLUE, RGBM);
    client().commands.say(buf);

    if (RGBM == -1) {
        sprintf(buf, "|unknown card: R=%04X G=%04X B=%04X", RED, GREEN, BLUE);
        client().commands.say(buf);
    }

    app().system->system_info(say_line);

    FrameLoop().run();

    app().renderer->deinit();

    client().settings.save();

    return 0;
}
