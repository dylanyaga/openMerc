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
#include "platform/platform.h"
#include "core/common.h"
#include "core/client.h"
#include "Common/protocol_codes.h"
#include "game/frame_loop.h"
#include "gfx/smooth.h"
#include "app/client_root.h"

void FrameLoop::start(void)
{
    reset_skill_order();
    app().init_done = 1;
    t = app().platform->ticks_ms();
}

void FrameLoop::run(void)
{
    start();
    while (!app().quit) {
        frame();
    }
}

void FrameLoop::frame(void)
{
    pump();
    heartbeat();
    statistics();
    look_timers();
    user_data();
    autowalk();
    receive();
    shop_timer();
    draw();
    clock();
}

void FrameLoop::pump(void)
{
    do_msg();
    if (client().logout.wantquit && client().logout.maynotquit) {
        client().logout.maynotquit--;
    }
}

void FrameLoop::heartbeat(void)
{
    if ((client().world.ticker & 15) == 0) {
        client().commands.ctick(client().world.ticker);
    }
}

void FrameLoop::statistics(void)
{
    if (step++ > 16) {
        client().frames.pskip = 100.0 * (float)skip / (float)client().frames.frame;
        client().frames.pidle = 100.0 * (float)client().frames.idle / (float)client().frames.xtime;
        skip = client().frames.frame = 0;
        client().frames.idle = client().frames.xtime = 0;
        step = 0;
    }

    client().frames.frame++;
}

void FrameLoop::look_timers(void)
{
    lookstep++;
    if (client().world.lookat && lookstep > QSIZE * 3) {
        if (client().world.lookat >= client().world.lookmax || client().world.looks[client().world.lookat].known == 0) {
            client().commands.autolook(client().world.lookat);
        }
        client().world.lookat = 0;
        lookstep = 0;
    }

    if (client().screen.look_timer) {
        client().screen.look_timer--;
    } else {
        client().world.show_look = 0;
    }

    if (client().world.show_shop && lookstep > QSIZE) {
        client().commands.look_quiet(client().world.shop.nr);
        lookstep = 0;
    }
}

void FrameLoop::user_data(void)
{
    optstep++;
    if (optstep > 4 && client().settings.pdata.changed) {
        send_options();
        optstep = 0;
    }
}

namespace {

/* the tile 7 steps from the player along x (dx) or y (dy): where the autowalk compass sends him */
int autowalk_tile(int dx, int dy)
{
    return (TILEX / 2 + 7 * dx) + TILEX * (TILEY / 2 + 7 * dy);
}

} // namespace

void FrameLoop::autowalk(void)
{
    if (client().frames.xtime > 0) {
        xtimer--;
    }

    if (client().input.xmove && xtimer < 1) {
        switch (client().input.xmove) {
        case 1:
            client().commands.move_quiet(client().world.map[autowalk_tile(-1, 0)].x,
                                         client().world.map[autowalk_tile(-1, 0)].y);
            break;
        case 3:
            client().commands.move_quiet(client().world.map[autowalk_tile(1, 0)].x,
                                         client().world.map[autowalk_tile(1, 0)].y);
            break;
        case 2:
            client().commands.move_quiet(client().world.map[autowalk_tile(0, -1)].x,
                                         client().world.map[autowalk_tile(0, -1)].y);
            break;
        case 4:
            client().commands.move_quiet(client().world.map[autowalk_tile(0, 1)].x,
                                         client().world.map[autowalk_tile(0, 1)].y);
            break;
        }
        xtimer = 4;
    }
}

void FrameLoop::receive(void)
{
    int tmp, panic = 0;

    do {
        do_msg();
        tmp = client().net.receive();
        panic++;
    } while (tmp && panic < 8192);

    tmp = client().net.apply_tick();
    if (tmp) {
        init = 1;
        client().interp.advance(client().world.map);
        client().world.spell_fx.expire(client().world.ticker);
    }
    if (client().logout.do_exit) {
        init = 0;
    }

    do_msg();
}

void FrameLoop::shop_timer(void)
{
    if (client().screen.noshop > 0) {
        client().screen.noshop--;
        client().world.show_shop = 0;
    }
}

void FrameLoop::draw(void)
{
    if (t > app().platform->ticks_ms() || skipinrow > 100) { // display frame only if we've got enough time
        if (init && renderer_smooth()) {
            /* the tick's picture is reached over its time: extra frames, the display's rate, with the characters
               and the camera part of the way; the last one (the tick's own) is shown at t as before */
            const unsigned int start = t - (unsigned int)tick_ms;
            unsigned int now;

            client().screen.subframe = true;
            while ((now = app().platform->ticks_ms()) + 2 < t) {
                client().screen.interp_f = now > start ? (float)(now - start) / (float)tick_ms : 0.0f;
                eng_display(init);
                renderer_show();
                while (app().platform->pump_events()) { /* all of them: the mouse reports faster than frames */
                }
            }
            client().screen.subframe = false;
            client().screen.interp_f = 1.0f;
        }
        eng_display(init);
        eng_flip(t);
        skipinrow = 0;
    } else {
        skip++;
        skipinrow++;
    }

    do_msg();
}

void FrameLoop::clock(void)
{
    int tick;

    if (client().net.t_size) {
        tick = TICK * QSIZE / client().net.t_size;
    } else {
        tick = TICK;
    }

    tick_ms = tick;
    t += tick;
    client().frames.ttime += tick;
    client().frames.xtime += tick;
}

void FrameLoop::send_options(void)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_user_data_tag;
    snprintf(e.body.user_data.name, sizeof(e.body.user_data.name), "%.78s", client().settings.pdata.cname);
    snprintf(e.body.user_data.description, sizeof(e.body.user_data.description), "%.156s",
             client().settings.pdata.desc);
    xlog(1, "Transfering user data...");
    client().net.post(e);
    client().settings.pdata.changed = 0;
    client().settings.save();
    xlog(1, "Transfer done.");
}
