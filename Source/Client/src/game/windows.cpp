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
#include "core/client.h"
#include "game/layout.h"
#include "game/windows.h"
#include "app/client_root.h"

static bool inside(const struct ui_rect &r, int x, int y)
{
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

/* the window under the pointer is brought to the front; its padlock locks and unlocks it (a right click puts the
   window back to where it starts); an unlocked window's title bar moves it and its grip resizes it */
int windows_mouse(int x, int y, int state)
{
    Layout &l = client().layout;

    if (l.drag.mode) { /* the pointer holds a window: every event is the drag's, wherever it is */
        UiWindow &w = l.windows[l.drag.id];

        if (state == MS_MOVE) {
            if (l.drag.mode == 1) {
                w.x = x - l.drag.grab_x;
                w.y = y - l.drag.grab_y;
                w.x = max(0, min(w.x, l.canvas_w - w.w));
                w.y = max(0, min(w.y, l.canvas_h - w.h));
                ui_place_window(l.drag.id);
            } else {
                ui_resize_to(l.drag.id, l.drag.w0 + x - l.drag.grab_x, l.drag.h0 + y - l.drag.grab_y);
            }
        } else if (state == MS_LB_UP || state == MS_RB_UP) {
            ui_anchor(l.drag.id);
            l.drag.mode = 0;
            l.dirty = true;
        }
        return 1;
    }
    if (state != MS_LB_DOWN && state != MS_RB_DOWN) {
        return 0;
    }
    int id = ui_window_at(x, y);

    if (id < 0) {
        return 0;
    }
    UiWindow &w = l.windows[id];

    ui_raise(id);
    if (state == MS_LB_DOWN && inside(ui_minimize_rect(id), x, y)) { /* rolls up to its title bar, and back down */
        w.minimized = !w.minimized;
        ui_place_window(id);
        w.x = max(0, min(w.x, l.canvas_w - w.w));
        w.y = max(0, min(w.y, l.canvas_h - w.h));
        ui_place_window(id);
        ui_anchor(id);
        l.dirty = true;
        return 1;
    }
    if (state == MS_LB_DOWN && ui_can_close(id) && inside(ui_close_rect(id), x, y)) { /* gone until the Menu opens it */
        ui_set_closed(id, true);
        return 1;
    }
    if (inside(ui_padlock_rect(id), x, y)) {
        if (state == MS_LB_DOWN) {
            w.locked = !w.locked;
            ui_anchor(id); /* a window the player has touched keeps its place from now on */
            l.dirty = true;
        } else {
            ui_reset_window(id);
            l.dirty = true;
        }
        return 1;
    }
    if (w.locked || state != MS_LB_DOWN) {
        return inside(ui_title_rect(id), x, y); /* a click on a title bar only raises the window */
    }
    if (!w.minimized && ui_window_info[id].resize != Resize::None && inside(ui_grip_rect(id), x, y)) {
        l.drag = {2, id, x, y, w.w, w.h};
        return 1;
    }
    if (inside(ui_title_rect(id), x, y)) {
        l.drag = {1, id, x - w.x, y - w.y, w.w, w.h};
        return 1;
    }
    return 0;
}
