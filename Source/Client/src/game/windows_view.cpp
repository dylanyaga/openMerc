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
#include <span>
#include "app/app.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/windows.h"
#include "app/client_root.h"

/* a handle drawn as rectangles of the frame's gold (and dark), offsets from its corner */
struct Part {
    int dx, dy, w, h;
    color_t color;
};

static void fill_parts(int x, int y, std::span<const Part> parts)
{
    for (const Part &p : parts) {
        app().renderer->fillrect(x + p.dx, y + p.dy, p.w, p.h, p.color);
    }
}

/* a padlock of the frame's gold: closed when the window is locked, its shackle lifted on one side when not */
static void draw_padlock(const struct ui_rect &r, bool locked)
{
    const color_t gold = locked ? rgb565(24, 40, 9) : rgb565(31, 63, 12);
    const color_t dark = rgb565(4, 6, 2);
    const Part closed[] = {
            {3, 0, 6, 1, gold}, {3, 1, 1, 4, gold}, {8, 1, 1, 4, gold}, {1, 5, 10, 8, gold}, {5, 7, 2, 3, dark}};
    const Part open[] = {{3, -1, 6, 1, gold}, {3, 0, 1, 4, gold}, {1, 5, 10, 8, gold}, {5, 7, 2, 3, dark}};

    fill_parts(r.x, r.y, locked ? std::span<const Part>(closed) : std::span<const Part>(open));
}

/* the minimize button: a bar while the window is open, a small box while it is rolled up */
static void draw_minimize(const struct ui_rect &r, bool minimized, bool locked)
{
    const color_t gold = locked ? rgb565(24, 40, 9) : rgb565(31, 63, 12); /* the padlock's gold */
    const color_t dark = rgb565(4, 6, 2);
    const Part open[] = {{1, 8, 10, 3, gold}};
    const Part rolled[] = {{1, 2, 10, 9, gold}, {3, 5, 6, 4, dark}};

    fill_parts(r.x, r.y, minimized ? std::span<const Part>(rolled) : std::span<const Part>(open));
}

/* the close button: a cross (two diagonals of 2x2 blocks), in the padlock's gold */
static void draw_close(const struct ui_rect &r, bool locked)
{
    const color_t gold = locked ? rgb565(24, 40, 9) : rgb565(31, 63, 12);
    Part cross[8];

    for (int i = 0; i < 4; i++) {
        cross[i] = {1 + 2 * i, 2 + 2 * i, 2, 2, gold};
        cross[4 + i] = {1 + 2 * (3 - i), 2 + 2 * i, 2, 2, gold};
    }
    fill_parts(r.x, r.y + 1, cross);
}

/* three short diagonals in the corner, as a window's grip is usually drawn */
static void draw_grip(const struct ui_rect &r)
{
    const color_t gold = rgb565(31, 63, 12);

    for (int n = 0; n < 3; n++) {
        for (int k = 0; k <= n; k++) {
            app().renderer->fillrect(r.x + r.w - 3 - 3 * k - 0, r.y + r.h - 3 - 3 * (n - k), 2, 2, gold);
        }
    }
}

void draw_window_handles(int id)
{
    const UiWindow &w = client().layout.windows[id];

    draw_padlock(ui_padlock_rect(id), w.locked);
    draw_minimize(ui_minimize_rect(id), w.minimized, w.locked);
    if (ui_can_close(id)) {
        draw_close(ui_close_rect(id), w.locked);
    }
    if (!w.locked && !w.minimized && ui_window_info[id].resize != Resize::None) {
        draw_grip(ui_grip_rect(id));
    }
}
