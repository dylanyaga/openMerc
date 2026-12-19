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
#include "app/app.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/windows.h"
#include "app/client_root.h"

/* a padlock of the frame's gold: closed when the window is locked, its shackle lifted on one side when not */
static void draw_padlock(const struct ui_rect &r, bool locked)
{
    const color_t gold = locked ? rgb565(24, 40, 9) : rgb565(31, 63, 12);
    const color_t dark = rgb565(4, 6, 2);
    int x = r.x + 1, y = r.y; /* 10 wide, 13 high */

    app().renderer->fillrect(x + 2, y + (locked ? 0 : -1), 6, 1, gold); /* the shackle: top, */
    app().renderer->fillrect(x + 2, y + (locked ? 1 : 0), 1, 4, gold);  /* the left side */
    if (locked) {
        app().renderer->fillrect(x + 7, y + 1, 1, 4, gold); /* and the right side, or lifted off it */
    }
    app().renderer->fillrect(x, y + 5, 10, 8, gold);    /* the body */
    app().renderer->fillrect(x + 4, y + 7, 2, 3, dark); /* the keyhole */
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
    if (!w.locked && ui_window_info[id].resize != Resize::None) {
        draw_grip(ui_grip_rect(id));
    }
}
