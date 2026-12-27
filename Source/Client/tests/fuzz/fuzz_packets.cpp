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
 * (make fuzz; README.MD "Tests").
 *
 * Per input: the world copy (map, pl, look, shop) is cleared, the input becomes
 * one uncompressed tick in tickbuf, client().net.apply_tick() parses it packet
 * by packet (sv_cmd) and runs the world's tick, and draw_frame() draws the
 * result on a renderer that reads every text and grid it is handed.
 *
 * An unknown packet byte makes client().net.apply_tick() end the program through
 * app().system->exit (a legitimate end, not a memory error); FuzzSystem's
 * exit jumps back here instead. main_sdl.cpp is left out: libFuzzer brings its
 * own main. The socket (FuzzSocket) and the system services (FuzzSystem: the
 * machine ID) are stubbed below, so nothing is sent and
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
#include "Common/packet.h"
#include "../null_platform.h"
#include "../null_renderer.h"
#include "game/layout.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/socket.h"
#include "platform/system.h"
#include "platform/sound.h"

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

/* reads what it is asked to draw, as the real one does */
class FuzzRenderer final : public NullRenderer {
  public:
    int isvisible(void) override
    {
        return 1;
    }
    int width(void) override
    {
        return UI_MIN_W;
    }
    int height(void) override
    {
        return UI_MIN_H;
    }
    void puttext(int, int, int, const char *text) override
    {
        read += strlen(text);
    }
    void name(const char *text, Foot) override
    {
        read += strlen(text);
    }
    void light(const WorldLight &l) override
    {
        read += l.tiles[0] + l.tiles[TILEX * TILEY * 4 - 1];
        lamps = l.count;
        for (int n = 0; n < l.count; n++) {
            read += l.sources[n].colour;
        }
    }
    void shadow(const Caster &, Foot, int source) override
    {
        lamp(source);
    }
    void shadow_on_wall(const Caster &, Foot, int source, int, int, bool, int) override
    {
        lamp(source);
    }
    void minimap(const Minimap &map, int, int, int, int) override
    {
        read += map.colours[0] + map.colours[1024 * 1024 - 1];
    }
    void weather(Weather, const WeatherGrid &grid, Foot) override
    {
        for (const unsigned char *list : {grid.amount, grid.light, grid.sheltered}) {
            read += list[0] + list[TILEX * TILEY - 1];
        }
    }

  private:
    volatile size_t read = 0;
    int lamps = 0;

    /* a shadow is of the sun (-1) or of a lamp that was given with the light */
    void lamp(int source)
    {
        if (source < -1 || source >= lamps) {
            abort();
        }
    }
};

static FuzzRenderer fuzz_renderer;
static ToldSprites all_told; /* the state every input starts with */
static NullPlatform fuzz_platform;

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc;
    (void)argv;
    app().socket = &fuzz_socket;
    app().system = &fuzz_system;
    static std::unique_ptr<Sound> sound = make_sdl_sound(); /* never initialised: plays nothing */
    app().sound = sound.get();
    app().platform = &fuzz_platform;
    app().renderer = &fuzz_renderer;
    client().world.start();
    layout_modern(UI_MIN_W, UI_MIN_H);

    /* the server means by a number what this client does: whatever comes is something that can be drawn */
    std::string err;
    if (!app().sprites.load_counted(MERC_CLIENT_DIR "/../../Resources/Sprites", err)) {
        fprintf(stderr, "fuzz_packets: %s\n", err.c_str());
        abort();
    }
    for (int n = 1; n <= CLIENT_SPRITE_MAX; n++) {
        all_told.means((uint32_t)n, n);
    }

    /* what engine() sets up before its loop */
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
    client().net.sprites = all_told;

    put_u16(client().net.tickbuf, (unsigned short)(n + 2)); /* not compressed */
    memcpy(client().net.tickbuf + 2, data, n);
    client().net.ticksize = client().net.tickstart = (int)n + 2;
    client().net.t_size = 1;
    if (setjmp(back)) {
        return 0; /* client().net.apply_tick() ended the program: an unknown packet */
    }
    if (client().net.apply_tick()) {
        draw_frame(1);
    }
    return 0;
}
