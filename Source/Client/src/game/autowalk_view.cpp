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
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "game/autowalk.h"
#include "app/client_root.h"

static const color_t GOLD = rgb(186, 165, 62); /* the gold of the title bars' buttons, a little lighter */

static void block(int x, int y, int w, int h, color_t col)
{
    app().renderer->fillrect(x, y, w, h, col);
}

/* the point of an arrow (a filled triangle) in the frame's gold, in the
   middle of square n, pointing out of it along the view's diagonal (2
   across, 1 up or down); worked out for top right, mirrored for the rest */
static void arrow(int n, int cx, int cy, color_t col)
{
    int fx = (n == 0 || n == 2) ? -1 : 1, fy = (n == 2 || n == 3) ? -1 : 1, x, y;
    /* tip, and the two ends of the base, around the centre (times 10); the
       base runs along the other diagonal of the view (2 across, 1 down) */
    const int tx = 60, ty = -30, ax = 20, ay = 30, bx = -60, by = -10;

    for (y = -5; y <= 5; y++) {
        for (x = -7; x <= 7; x++) {
            int px = x * 10, py = y * 10;
            /* inside the triangle: on the same side of all three edges */
            long d1 = (long)(px - ax) * (ty - ay) - (long)(tx - ax) * (py - ay);
            long d2 = (long)(px - tx) * (by - ty) - (long)(bx - tx) * (py - ty);
            long d3 = (long)(px - bx) * (ay - by) - (long)(ax - bx) * (py - by);

            if ((d1 >= 0 && d2 >= 0 && d3 >= 0) || (d1 <= 0 && d2 <= 0 && d3 <= 0)) {
                block(cx + x * fx, cy + y * fy, 1, 1, col);
            }
        }
    }
}

/* each direction's letter in the box's corner, in the game's font at double size; its arrow (draw_autowalk) lies
   a step along the isometric diagonal towards the middle */
static void letter_art(int n)
{
    static const char *const letter[4] = {"N", "E", "W", "S"};
    const struct ui_rect &p = client().layout.panels[UI_AUTOWALK];
    const int x0 = (n == 0 || n == 2) ? 4 : p.w - 16, y0 = n < 2 ? 4 : p.h - 22; /* the corners */
    TextStyle style;

    style.color = GOLD;
    style.scale = 2;
    ui_text(p.x + x0, p.y + y0, 1, style, letter[n]);
}

static void draw_autowalk(void)
{
    int n;
    color_t col;

    if (!client().layout.panels[UI_AUTOWALK].w) {
        return;
    }
    for (n = 0; n < 4; n++) {
        letter_art(n);
    }
    for (n = 0; n < 4; n++) {
        if (client().input.xmove == Autowalk::dir[n]) {
            col = rgb565(31, 63, 12); /* walking this way: bright */
        } else if (client().autowalk.hover == n) {
            col = rgb565(31, 56, 10);
        } else {
            col = rgb565(28, 47, 11); /* the frame's gold */
        }
        arrow(n, client().layout.panels[UI_AUTOWALK].x + ui_walk_square(n).x + 15,
              client().layout.panels[UI_AUTOWALK].y + ui_walk_square(n).y + 8, col);
    }
}

static int autowalk_mouse_entry(int x, int y, int state)
{
    return client().autowalk.mouse(x, y, state);
}

const Panel autowalk_panel = {UI_AUTOWALK, autowalk_mouse_entry, draw_autowalk};
