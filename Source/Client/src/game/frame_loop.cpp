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

void FrameLoop::autowalk(void)
{
    if (client().frames.xtime > 0) {
        xtimer--;
    }

    if (client().input.xmove && xtimer < 1) {
        switch (client().input.xmove) {
        case 1:
            client().commands.move_quiet(client().world.map[10 + TILEX * 17].x, client().world.map[10 + TILEX * 17].y);
            break;
        case 3:
            client().commands.move_quiet(client().world.map[24 + TILEX * 17].x, client().world.map[24 + TILEX * 17].y);
            break;
        case 2:
            client().commands.move_quiet(client().world.map[17 + TILEX * 10].x, client().world.map[17 + TILEX * 10].y);
            break;
        case 4:
            client().commands.move_quiet(client().world.map[17 + TILEX * 24].x, client().world.map[17 + TILEX * 24].y);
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

    t += tick;
    client().frames.ttime += tick;
    client().frames.xtime += tick;
}

void FrameLoop::send_options(void)
{
    unsigned char buf[16] = {0};
    int n;

    buf[0] = CL_CMD_SETUSER;

    switch (client().net.opt_step) {
    case 0:
        buf[1] = 0;
        buf[2] = 0;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n];
        }
        xlog(1, "Transfering user data...");
        break;
    case 1:
        buf[1] = 0;
        buf[2] = 13;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 13];
        }
        break;
    case 2:
        buf[1] = 0;
        buf[2] = 26;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 26];
        }
        break;
    case 3:
        buf[1] = 0;
        buf[2] = 39;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 39];
        }
        break;
    case 4:
        buf[1] = 0;
        buf[2] = 52;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 52];
        }
        break;
    case 5:
        buf[1] = 0;
        buf[2] = 65;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 65];
        }
        break;

    case 6:
        buf[1] = 1;
        buf[2] = 0;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n];
        }
        break;
    case 7:
        buf[1] = 1;
        buf[2] = 13;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 13];
        }
        break;
    case 8:
        buf[1] = 1;
        buf[2] = 26;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 26];
        }
        break;
    case 9:
        buf[1] = 1;
        buf[2] = 39;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 39];
        }
        break;
    case 10:
        buf[1] = 1;
        buf[2] = 52;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 52];
        }
        break;
    case 11:
        buf[1] = 1;
        buf[2] = 65;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 65];
        }
        break;

    case 12:
        buf[1] = 2;
        buf[2] = 0;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 78];
        }
        break;
    case 13:
        buf[1] = 2;
        buf[2] = 13;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 91];
        }
        break;
    case 14:
        buf[1] = 2;
        buf[2] = 26;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 104];
        }
        break;
    case 15:
        buf[1] = 2;
        buf[2] = 39;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 117];
        }
        break;
    case 16:
        buf[1] = 2;
        buf[2] = 52;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 130];
        }
        break;
    case 17:
        buf[1] = 2;
        buf[2] = 65;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 143];
        }
        client().settings.pdata.changed = 0;
        client().settings.save();
        xlog(1, "Transfer done.");
        break;
    }
    client().net.send(buf);
    client().net.opt_step++;
}
