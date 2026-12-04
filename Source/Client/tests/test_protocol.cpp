/*
 * Client unit tests for the server packet parser (net/protocol.c, linked as
 * it is): what a broken or hostile server can send must be rejected, not
 * followed. The few things protocol.c uses from the rest of the client are
 * stubbed here; what the handlers write lands in the stub globals below.
 */
#include "doctest.h"

#include <cstdarg>
#include <cstring>

extern "C" {
#include "core/compat.h"
#include "core/common.h"
#include "core/client.h"
#include "net/packet.h"

int sv_cmd(unsigned char *buf);

/* the client's state protocol.c reads and writes (engine.c, input.c, main.c) */
struct cplayer pl;
struct cmap *map;
struct look look;
struct skilltab *skilltab;
unsigned int show_look, show_shop;
int look_timer, ctick, do_exit, load;

/* what protocol.c calls; nothing here is about drawing or the network */
void add_look(unsigned short, char *, unsigned short)
{}
void do_msg(void)
{}
void engine_tick(void)
{}
void plat_message(const char *, const char *, int)
{}
void plat_sleep(int)
{}
int play_sound(char *, int, int)
{
    return 0;
}
void render_deinit(void)
{}
void setup_close(void)
{}
void setup_motd(const char *)
{}
void setup_status(const char *)
{}
int skill_cmp(const void *, const void *)
{
    return 0;
}
void tlog(char *, char)
{}
void xlog(char, char *, ...)
{}
void plat_load_unique(unsigned int *u1, unsigned int *u2)
{
    *u1 = *u2 = 0;
}
void plat_save_unique(unsigned int, unsigned int)
{}
int plat_net_init(void)
{
    return 0;
}
int plat_net_parse_ip(const char *, uint32_t *addr)
{
    *addr = 0;
    return 0;
}
int plat_net_lookup(const char *, uint32_t *addr)
{
    *addr = 0;
    return 0;
}
int plat_net_connect(uint32_t, int)
{
    return 0;
}
int plat_net_send(const void *, int len)
{
    return len;
}
int plat_net_recv(void *, int)
{
    return -1;
}
void plat_net_set_nonblocking(void)
{}
void plat_net_close(void)
{}
int plat_net_last_error(void)
{
    return 0;
}
}

namespace {

/* one packet, the rest of a 64-byte buffer zero (sv_cmd may read a few
   bytes past a short packet, as on the real tick buffer) */
struct Packet {
    unsigned char b[64] = {};
    explicit Packet(int kind)
    {
        b[0] = (unsigned char)kind;
    }
};

} // namespace

TEST_CASE("protocol: SV_IGNORE skips its length, but never less than its own 5 bytes")
{
    /* a length below 5 left the parser in place (0: tick_do looped forever)
       or moved it back before the tick buffer (negative) */
    const int bad[] = {0, 1, 4, -1, -5, (int)0x80000000};
    for (int len : bad) {
        Packet p(SV_IGNORE);
        put_u32(p.b + 1, (unsigned)len);
        CHECK(sv_cmd(p.b) == -1);
    }
    const int good[] = {5, 16, 1024};
    for (int len : good) {
        Packet p(SV_IGNORE);
        put_u32(p.b + 1, (unsigned)len);
        CHECK(sv_cmd(p.b) == len);
    }
}
