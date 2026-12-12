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
 * libFuzzer target: what the server sends, the client's untrusted input
 * (make fuzz; README.MD "Tests"; tests/screens/replay.cpp is what this borrows from).
 *
 * Once: the client is set up as tests/screens/replay.cpp does it (SDL's dummy
 * video and audio drivers, the graphics from the game folder: FUZZ_GAME, or
 * build/linux). Per input: the world copy (map, pl, look, shop) is cleared,
 * the input becomes one uncompressed tick in tickbuf, client().net.apply_tick() parses it
 * packet by packet (sv_cmd) and runs engine_tick(), and eng_display() draws
 * the result.
 *
 * An unknown packet byte makes client().net.apply_tick() end the program through
 * app().system->exit (a legitimate end, not a memory error); FuzzSystem's
 * exit jumps back here instead. main_sdl.cpp is left out: libFuzzer brings its
 * own main, and this installs the platform itself (the real SdlPlatform).
 * The socket (FuzzSocket) and the system services (FuzzSystem: the machine
 * ID, the system info) are stubbed below, so nothing is sent and
 * ~/.local/share/openMerc/machine_id is never touched.
 */
#include "core/compat.h"
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/common.h"
#include "core/client.h"
#include "gfx/software_renderer.h"
#include "Common/packet.h"
#include "platform/platform_sdl.h"
#include "game/layout.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/socket.h"
#include "platform/system.h"
#include "platform/sound.h"

void eng_display(int init);

static jmp_buf back;
static int exits;

/* ---- the connection (platform/socket.h) and the system services (platform/system.h) ---- */

/* nothing is sent, nothing arrives */
class FuzzSocket final : public Socket {
  public:
    int init(void) override
    {
        return 0;
    }
    int parse_ip(const char *text, uint32_t *addr) override
    {
        (void)text;
        *addr = 0;
        return 0;
    }
    int lookup(const char *host, uint32_t *addr) override
    {
        (void)host;
        *addr = 0;
        return 0;
    }
    int connect(uint32_t addr, int port) override
    {
        (void)addr;
        (void)port;
        return 0;
    }
    int send(const void *buf, int len) override
    {
        (void)buf;
        return len;
    }
    int recv(void *buf, int len) override
    {
        (void)buf;
        (void)len;
        return again;
    }
    void set_nonblocking(void) override
    {}
    void close(void) override
    {}
    int last_error(void) override
    {
        return 0;
    }
};

static FuzzSocket fuzz_socket;

/* no instance lock, no machine ID, nothing reported; exit jumps back */
class FuzzSystem final : public System {
  public:
    int instance_check(void) override
    {
        return 0;
    }
    void system_info(void (*)(char *)) override
    {}
    void load_unique(unsigned int *u1, unsigned int *u2) override
    {
        *u1 = *u2 = 0;
    }
    void save_unique(unsigned int, unsigned int) override
    {}
    [[noreturn]] void exit(int) override
    {
        exits++;
        longjmp(back, 1);
    }
};

static FuzzSystem fuzz_system;

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    const char *game = getenv("FUZZ_GAME");

    (void)argc;
    (void)argv;
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    setenv("SDL_AUDIODRIVER", "dummy", 1);
    snprintf(app().data_dir, sizeof(app().data_dir), "%s/", game ? game : MERC_CLIENT_DIR "/build/linux");
    app().socket = &fuzz_socket;
    app().system = &fuzz_system;
    static std::unique_ptr<Sound> sound = make_sdl_sound(); /* never initialised: plays nothing */
    app().sound = sound.get();
    static SdlPlatform platform;
    app().platform = &platform;
    static SoftwareRenderer renderer;
    app().renderer = &renderer;

    app().platform->window_create();
    client().settings.load();
    init_engine();
    if (app().renderer->init(MODEX, MODEY)) {
        fprintf(stderr, "fuzz_packets: render_init failed\n");
        abort();
    }
    app().renderer->init_sprites();
    if (app().renderer->resize(UI_MIN_W, UI_MIN_H,
                               1)) { /* the game's canvas and layout, as apply_layout() makes them */
        fprintf(stderr, "fuzz_packets: resize failed\n");
        abort();
    }
    layout_modern(UI_MIN_W, UI_MIN_H);

    /* what engine() sets up before its loop */
    reset_skill_order();
    app().init_done = 1;
    client().input.mx = client().input.my = 0;
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    size_t n = size < 0x7fff - 2 ? size : 0x7fff - 2;

    memset(client().world.map.data(), 0, sizeof(struct cmap) * MAPX * MAPY);
    memset(&client().world.pl, 0, sizeof(client().world.pl));
    memset(&client().world.look, 0, sizeof(client().world.look));
    memset(&client().world.shop, 0, sizeof(client().world.shop));
    client().logout.do_exit = 0;

    put_u16(client().net.tickbuf, (unsigned short)(n + 2)); /* not compressed */
    memcpy(client().net.tickbuf + 2, data, n);
    client().net.ticksize = client().net.tickstart = (int)n + 2;
    client().net.t_size = 1;
    if (setjmp(back)) {
        return 0; /* client().net.apply_tick() ended the program: an unknown packet */
    }
    if (client().net.apply_tick()) {
        eng_display(1);
    }
    return 0;
}
