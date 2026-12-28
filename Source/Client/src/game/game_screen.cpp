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
 * The game's screen (app/screen.h): what the keys, the typed characters, the
 * mouse and its wheel do while the game runs.
 */
#include "core/compat.h"
#include "platform/keys.h"
#include "platform/platform.h"
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "app/app.h"
#include "app/client_root.h"
#include "app/screen.h"
#include "app/window_store.h"
#include "game/layout.h"
#include "game/log_scroll.h"
#include "game/mouse.h"
#include "game/panel.h"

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
    case 6:
        set.pdata.hide = !set.pdata.hide;
        break;
    case 7:
        set.pdata.show_names = !set.pdata.show_names;
        break;
    case 8:
        set.hide_trees = !set.hide_trees;
        break;
    case 9:
        app().renderer->savescreen();
        break;
    case 10:
        xlog(2, "Set gamma correction to %1.2f", (double)app().renderer->cycle_gamma());
        break;
    case 11:
        xlog(2, " ");
        xlog(2, "Client Version %d.%02d.%02d", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);
        xlog(2, "Server Version %d.%02d.%02d", client().net.ser_ver >> 16, (client().net.ser_ver >> 8) & 255,
             client().net.ser_ver & 255);
        xlog(2, "Skip=%d%% Idle=%d%%", client().frames.pskip, client().frames.pidle);
        break;
    case 12:
        client().logout.request_exit();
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

        if (held_keys() & (HELD_SHIFT | HELD_CTRL)) {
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
        client().quest_page.close();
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
    if (ui_inside(UI_QUEST, client().input.mx, client().input.my)) { /* a quest longer than its window */
        client().quest_page.scroll(-3 * dir);
        return;
    }
    if (ui_inside(UI_QUESTS, client().input.mx, client().input.my)) {
        client().quest_log.scroll(-2 * dir);
        return;
    }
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
    if (ui_in_world(client().input.mx, client().input.my)) {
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

/* the window's close button: as leaving from the game (the tavern's rules apply) */
void GameScreen::close_request(void)
{
    client().logout.request_exit();
}
