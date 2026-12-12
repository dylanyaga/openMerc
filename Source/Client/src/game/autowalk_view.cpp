#include "core/compat.h"
#include "app/app.h"
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/autowalk.h"
#include "app/client_root.h"

/* the point of an arrow (a filled triangle) in the frame's gold, in the
   middle of square n, pointing out of it along the view's diagonal (2
   across, 1 up or down); worked out for top right, mirrored for the rest */
static void arrow(int n, int cx, int cy, unsigned short col)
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
                app().renderer->fillrect(cx + x * fx, cy + y * fy, 1, 1, col);
            }
        }
    }
}

static void draw_autowalk(void)
{
    int n;
    unsigned short col;

    if (!client().layout.panels[UI_AUTOWALK].w) {
        return;
    }
    for (n = 0; n < 4; n++) {
        if (client().input.xmove == Autowalk::dir[n]) {
            col = (unsigned short)((31 << 11) | (63 << 5) | 12); /* walking this way: bright */
        } else if (client().autowalk.hover == n) {
            col = (unsigned short)((31 << 11) | (56 << 5) | 10);
        } else {
            col = (unsigned short)((28 << 11) | (47 << 5) | 11); /* the frame's gold */
        }
        arrow(n, client().layout.panels[UI_AUTOWALK].x + ui_walk_square[n].x + 15,
              client().layout.panels[UI_AUTOWALK].y + ui_walk_square[n].y + 8, col);
    }
}

static int autowalk_mouse_entry(int x, int y, int state)
{
    return client().autowalk.mouse(x, y, state);
}

const Panel autowalk_panel = {UI_AUTOWALK, autowalk_mouse_entry, draw_autowalk};
