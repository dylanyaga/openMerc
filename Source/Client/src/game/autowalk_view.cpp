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

/* the compass's art from the frame picture (sprite 1): each direction's own
   brown square (the classic ones at the corners of the world) with its
   letter beside it, on the inner side */
static void square_art(int n)
{
    static const struct ui_rect square[4] = {
            {149, 307, 30, 16}, {621, 307, 30, 16}, {215, 509, 30, 16}, {555, 509, 30, 16}};
    static const struct ui_rect letter[4] = {
            {278, 566, 14, 13}, {319, 566, 11, 13}, {276, 582, 17, 13}, {320, 583, 10, 13}};
    static const int letter_x[4] = {5, 237, 3, 237}; /* in the panel: N and W left of their squares, E and S right */
    const struct ui_rect &p = client().layout.panels[UI_AUTOWALK], &q = ui_walk_square[n];
    Renderer &r = *app().renderer;

    if (n == 0) { /* North's top left corner in the frame holds a piece of another line */
        r.sprite_rect(1, 157, 307, 22, 3, p.x + q.x + 8, p.y + q.y, 22, 3);
        r.sprite_rect(1, 149, 310, 30, 13, p.x + q.x, p.y + q.y + 3, 30, 13);
    } else {
        r.sprite_rect(1, square[n].x, square[n].y, 30, 16, p.x + q.x, p.y + q.y, 30, 16);
    }
    r.sprite_rect(1, letter[n].x, letter[n].y, letter[n].w, letter[n].h, p.x + letter_x[n], p.y + q.y + 1, letter[n].w,
                  letter[n].h);
}

static void draw_autowalk(void)
{
    int n;
    unsigned short col;

    if (!client().layout.panels[UI_AUTOWALK].w) {
        return;
    }
    for (n = 0; n < 4; n++) {
        square_art(n);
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
