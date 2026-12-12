#include "core/compat.h"
#include "app/app.h"
#include "platform/sound.h"
#include <stdio.h>
#include <string.h>
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panels.h"
#include "app/client_root.h"

/* ---- active spells ----

   The server sends a spell's time left only as sixteenths of its duration
   (pl.active, 16 = just cast). The client times the sixteenths: once it has
   seen one pass from start to end (the spell appearing at 16, or one drop to
   the next), it knows a sixteenth's length and estimates the rest. */

static struct {
    int sprite; /* the spell this slot shows (a new one starts over) */
    int value;  /* pl.active last seen */
    int since;  /* ticker when it became that value */
    int edge;   /* since is the start of a sixteenth (cast, or a drop) */
    int step;   /* ticks per sixteenth, 0 = not known yet */
} est[20];

static void spells_track(void)
{
    int n, v;

    for (n = 0; n < MAXSPELL; n++) {
        v = client().world.pl.active[n];
        if (client().world.pl.spell[n] != est[n].sprite) {
            est[n].sprite = client().world.pl.spell[n];
            est[n].value = v;
            est[n].since = client().world.ticker;
            est[n].edge = v >= 16; /* seen from its start */
            est[n].step = 0;
        } else if (v < est[n].value) {
            if (est[n].edge) {
                est[n].step = (client().world.ticker - est[n].since) / (est[n].value - v);
            }
            est[n].value = v;
            est[n].since = client().world.ticker;
            est[n].edge = 1;
        } else if (v > est[n].value) { /* cast again: starts over */
            est[n].value = v;
            est[n].since = client().world.ticker;
            est[n].edge = v >= 16;
            est[n].step = 0;
        }
    }
}

int spell_ticks_left(int n)
{
    int left;

    if (!client().world.pl.spell[n] || !est[n].step) {
        return -1;
    }
    /* just after a drop to v, (v + 1) sixteenths are left; at 16 exactly 16 */
    left = (est[n].value >= 16 ? 16 : est[n].value + 1) * est[n].step - (client().world.ticker - est[n].since);
    return max(0, left);
}

void spells_draw(void)
{
    int n, k = 0, x, y, per_row, active = 0, left;
    char buf[16];

    if (!client().layout.panels[UI_SPELLS].w) {
        return;
    }
    spells_track();
    for (n = 0; n < MAXSPELL; n++) {
        active += client().world.pl.spell[n] != 0; /* (the panel's height: engine.cpp, before the frame) */
    }
    per_row = client().layout.panels[UI_SPELLS].w / 53;
    if (!active) {
        app().renderer->xputtext(client().layout.panels[UI_SPELLS].x + 8, client().layout.panels[UI_SPELLS].y + 16, 3,
                                 (char *)"No spells active.");
        return;
    }
    for (n = 0; n < MAXSPELL; n++) {
        if (!client().world.pl.spell[n]) {
            continue;
        }
        if (k / per_row * 44 + 44 > client().layout.panels[UI_SPELLS].h) {
            break; /* no room for more rows */
        }
        x = client().layout.panels[UI_SPELLS].x + 2 + (k % per_row) * 53;
        y = client().layout.panels[UI_SPELLS].y + 2 + (k / per_row) * 44;
        k++;
        app().renderer->copyspritex(client().world.pl.spell[n], x + 14, y + 2,
                                    15 - min(15, client().world.pl.active[n]));
        /* the sixteenths left */
        app().renderer->fillrect(x + 2, y + 28, 49, 4, 0);
        app().renderer->fillrect(x + 2, y + 28, min(16, max(0, client().world.pl.active[n])) * 49 / 16, 4,
                                 (unsigned short)((6 << 11) | (40 << 5) | 31));
        left = spell_ticks_left(n);
        if (left >= 0) {
            left = (left + TICKS - 1) / TICKS;
            snprintf(buf, sizeof(buf), "%d:%02d", left / 60, left % 60);
            app().renderer->xputtext(x + (53 - (int)strlen(buf) * 6) / 2, y + 34, 1, (char *)"%s", buf);
        }
    }
}

/* ---- autowalk ---- */

/* the squares: North, East, West, South; xmove's values for them (the
   classic squares at the world's corners: input.cpp mouse_mapbox) */
static const int walk_dir[4] = {1, 4, 2, 3};
static int walk_hover = -1;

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

void autowalk_draw(void)
{
    int n;
    unsigned short col;

    if (!client().layout.panels[UI_AUTOWALK].w) {
        return;
    }
    for (n = 0; n < 4; n++) {
        if (client().input.xmove == walk_dir[n]) {
            col = (unsigned short)((31 << 11) | (63 << 5) | 12); /* walking this way: bright */
        } else if (walk_hover == n) {
            col = (unsigned short)((31 << 11) | (56 << 5) | 10);
        } else {
            col = (unsigned short)((28 << 11) | (47 << 5) | 11); /* the frame's gold */
        }
        arrow(n, client().layout.panels[UI_AUTOWALK].x + ui_walk_square[n].x + 15,
              client().layout.panels[UI_AUTOWALK].y + ui_walk_square[n].y + 8, col);
    }
}

int autowalk_mouse(int x, int y, int state)
{
    int n;

    walk_hover = -1;
    if (!client().layout.panels[UI_AUTOWALK].w || !ui_inside(UI_AUTOWALK, x, y)) {
        return 0;
    }
    x -= client().layout.panels[UI_AUTOWALK].x;
    y -= client().layout.panels[UI_AUTOWALK].y;
    for (n = 0; n < 4; n++) {
        if (x >= ui_walk_square[n].x - 2 && x < ui_walk_square[n].x + ui_walk_square[n].w + 2 &&
            y >= ui_walk_square[n].y - 2 && y < ui_walk_square[n].y + ui_walk_square[n].h + 2) {
            walk_hover = n;
            if (state == MS_LB_UP) {
                client().input.xmove = walk_dir[n];
                app().sound->play("sfx/click.wav", -1000, 0); /* as the other buttons */
            }
        }
    }
    return 1;
}
