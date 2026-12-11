/*
 * libFuzzer target: what the server sends, the client's untrusted input
 * (make fuzz; README.MD "Tests"; tests/screens/replay.cpp is what this borrows from).
 *
 * Once: the client is set up as tests/screens/replay.cpp does it (SDL's dummy
 * video and audio drivers, the graphics from the game folder: FUZZ_GAME, or
 * build/linux). Per input: the world copy (map, pl, look, shop) is cleared,
 * the input becomes one uncompressed tick in tickbuf, tick_do() parses it
 * packet by packet (sv_cmd) and runs engine_tick(), and eng_display() draws
 * the result.
 *
 * The fuzz build compiles the client with -DFUZZ_EXIT (compat.h turns exit
 * into fuzz_exit): an unknown packet byte makes tick_do() exit the program
 * (a legitimate end, not a memory error), and fuzz_exit() jumps back here
 * instead. platform_sdl.cpp's main() is renamed (-Dmain=client_sdl_main): libFuzzer brings its own.
 * The network layer, the machine ID and the system info are stubbed below,
 * so nothing is sent and ~/.local/share/openMerc/machine_id is never
 * touched.
 */
#include "core/compat.h"
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "Common/packet.h"
#include "platform/platform.h"

extern char path[];
extern int do_exit, init_done;
extern int mx, my;
extern struct skilltab *skilltab;
extern struct skilltab _skilltab[MAXSKILL];
extern struct cplayer pl;
extern struct cmap *map;
extern struct look look, shop;
extern unsigned char tickbuf[];
extern int ticksize, tickstart, t_size;

void conv_init(void);
void init_pnglib(void);
int tick_do(void);
void eng_display(int init);

static jmp_buf back;
static int exits;

void fuzz_exit(int status)
{
    (void)status;
    exits++;
    longjmp(back, 1);
}

/* ---- the network layer, the machine ID, the system info (platform.h) ---- */

int plat_net_init(void)
{
    return 0;
}
int plat_net_parse_ip(const char *text, uint32_t *addr)
{
    (void)text;
    *addr = 0;
    return 0;
}
int plat_net_lookup(const char *host, uint32_t *addr)
{
    (void)host;
    *addr = 0;
    return 0;
}
int plat_net_connect(uint32_t addr, int port)
{
    (void)addr;
    (void)port;
    return 0;
}
int plat_net_send(const void *buf, int len)
{
    (void)buf;
    return len;
}
int plat_net_recv(void *buf, int len)
{
    (void)buf;
    (void)len;
    return PLAT_NET_AGAIN;
}
void plat_net_set_nonblocking(void)
{}
void plat_net_close(void)
{}
int plat_net_last_error(void)
{
    return 0;
}
int plat_instance_check(void)
{
    return 0;
}
void plat_system_info(void (*say_line)(char *line))
{
    (void)say_line;
}
void plat_load_unique(unsigned int *u1, unsigned int *u2)
{
    *u1 = *u2 = 0;
}
void plat_save_unique(unsigned int u1, unsigned int u2)
{
    (void)u1;
    (void)u2;
}

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    const char *game = getenv("FUZZ_GAME");
    int nr;

    (void)argc;
    (void)argv;
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    setenv("SDL_AUDIODRIVER", "dummy", 1);
    snprintf(path, 256, "%s/", game ? game : MERC_CLIENT_DIR "/build/linux");

    plat_window_create();
    load_options();
    init_engine();
    if (render_init(MODEX, MODEY)) {
        fprintf(stderr, "fuzz_packets: render_init failed\n");
        abort();
    }
    init_xalloc();
    conv_init();
    init_pnglib();
    render_init_sprites();

    /* what engine() sets up before its loop */
    skilltab = (struct skilltab *)malloc(sizeof(_skilltab));
    memcpy(skilltab, _skilltab, sizeof(_skilltab));
    for (nr = 0; nr < MAXSKILL; nr++) {
        skilltab[nr].attrib[0] = 1;
    }
    init_done = 1;
    mx = my = 0;
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    size_t n = size < 0x7fff - 2 ? size : 0x7fff - 2;

    memset(map, 0, sizeof(struct cmap) * MAPX * MAPY);
    memset(&pl, 0, sizeof(pl));
    memset(&look, 0, sizeof(look));
    memset(&shop, 0, sizeof(shop));
    do_exit = 0;

    put_u16(tickbuf, (unsigned short)(n + 2)); /* not compressed */
    memcpy(tickbuf + 2, data, n);
    ticksize = tickstart = (int)n + 2;
    t_size = 1;
    if (setjmp(back)) {
        return 0; /* tick_do() ended the program: an unknown packet */
    }
    if (tick_do()) {
        eng_display(1);
    }
    return 0;
}
