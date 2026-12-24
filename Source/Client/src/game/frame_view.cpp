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
 * One frame of the game: the world, the windows over it, what opens over
 * those, and the thing in the player's hand at the mouse; and showing it when
 * its time has come.
 */
#include "core/compat.h"
#include "platform/platform.h"
#include "gfx/fx_bits.h"
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "game/draw_list.h"
#include "game/iso.h"
#include "game/layout.h"
#include "game/mirror.h"
#include "game/mouse.h"
#include "game/panel.h"
#include "game/panel_draw.h"
#include "app/app.h"
#include "app/client_root.h"

/* what the frame shows is brought up to date: what lies under the mouse, the skill list's length */
static void before_the_picture(bool playing)
{
    int spells;
    const int learned = client().stats.learned(&spells);

    mouse(client().input.mx, client().input.my, MS_MOVE);
    app().platform->set_cursor(client().input.cursor_type);
    client().item_tip.hover(playing ? tip_target() : TipTarget(), app().platform->ticks_ms());

    ui_fit_skills(learned, spells);
    scroll_skills(0); /* within the list, if it has become shorter */
    if (playing && client().world.show_shop) {
        client().world.show_look = 0;
    }
}

static void draw_world(bool playing)
{
    ScreenState &screen = client().screen;
    const cmap &me = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX];

    if (playing) {
        screen.xoff = WORLD_XOFF - me.obj_xoff; /* the world moves under the player, who stays in the middle */
        screen.yoff = -me.obj_yoff;
    }
    gather_world(screen.draw_list, playing);
    if (playing && screen.interp_f < 1.0f) {
        client().interp.apply(screen.draw_list, screen.interp_f);
    }
    if (playing) {
        int dx, dy; /* the tiles are drawn so far from where the tick has them */

        client().interp.shift(0, screen.interp_f, &dx, &dy);
        if (screen.lit != client().world.ticker) {
            client().world.lights.update(client().world.map, client().world.clouds, client().forms, *app().renderer);
            screen.lit = client().world.ticker;
        }
        screen.draw_list.xoff = screen.xoff + dx, screen.draw_list.yoff = screen.yoff + dy;
        client().world.lights.place(screen.draw_list, screen.xoff + dx, screen.yoff + dy, client().forms,
                                    *app().renderer);
        look_into_mirrors(screen.draw_list, screen.xoff + dx, screen.yoff + dy);
    }
    submit_draw_list(screen.draw_list, *app().renderer);
    if (!screen.draw_list.selected_visible) { /* gone from sight */
        client().input.selected_char = 0;
    }
    if (playing && screen.mapped != client().world.ticker) {
        colour_minimap(*app().renderer);
        screen.mapped = client().world.ticker;
    }
}

/* the thing the player holds, lit where a click would do something with it */
static void draw_hand(void)
{
    const InputState &in = client().input;
    const bool lit = in.cursor_type == CT_DROP || in.cursor_type == CT_SWAP || in.cursor_type == CT_USE;

    if (client().world.pl.citem) {
        app().renderer->icon(client().world.pl.citem, in.mouse_x - 16, in.mouse_y - 16, lit ? FX_LIT : 0);
    }
}

void draw_frame(bool playing)
{
    if (!app().renderer->isvisible()) {
        return;
    }
    before_the_picture(playing);
    ui_draw_background(); /* the stone the world lies on, round the diamond of its tiles */
    draw_world(playing);
    draw_panels(playing);
    if (playing) {
        draw_overlays();
        draw_item_tip();
        draw_hand();
    }
}

void wait_until(unsigned int at)
{
    const int early = (int)(at - app().platform->ticks_ms());

    if (early > 0) {
        client().frames.idle += early;
    }
    do {
        if (!app().platform->pump_events()) {
            app().platform->sleep(1);
        }
    } while (at > app().platform->ticks_ms());
}

void show_frame(unsigned int at)
{
    wait_until(at);
    app().renderer->flip();
}
