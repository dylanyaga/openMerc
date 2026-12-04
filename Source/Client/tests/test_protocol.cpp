/*
 * Client unit tests for the server packet parser (net/protocol.c, linked as
 * it is): what a broken or hostile server can send must be rejected, not
 * followed. The few things protocol.c uses from the rest of the client are
 * stubbed here; what the handlers write lands in the stub globals below.
 */
#include "doctest.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

extern "C" {
#include "core/compat.h"
#include "core/common.h"
#include "core/client.h"
#include "net/packet.h"

int sv_cmd(unsigned char *buf);
int so_login(unsigned char *buf);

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
static char last_status[256];
void setup_status(const char *text)
{
    snprintf(last_status, sizeof(last_status), "%s", text);
}
int skill_cmp(const void *, const void *)
{
    return 0;
}
void tlog(char *, char)
{}
static const char *last_xlog_format;
void xlog(char, char *format, ...)
{
    last_xlog_format = format;
}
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

TEST_CASE("protocol: SV_SETCHAR_ITEM, _WORN and _SPELL write only their own slots")
{
    /* a slot number outside the array was logged as invalid, then written
       anyway: anywhere relative to pl */
    struct Kind {
        int sv, slots;
    };
    const Kind kinds[] = {{SV_SETCHAR_ITEM, 40}, {SV_SETCHAR_WORN, 20}, {SV_SETCHAR_SPELL, 20}};
    const int bad[] = {-1, -100000, (int)0x80000000, 0x7fffffff};
    for (const Kind &k : kinds) {
        for (int slot : bad) {
            memset(&pl, 0x5a, sizeof(pl));
            static unsigned char before[sizeof(pl)];
            memcpy(before, &pl, sizeof(pl));
            Packet p(k.sv);
            put_u32(p.b + 1, (unsigned)slot);
            put_u16(p.b + 5, 1234);
            put_u16(p.b + 7, 77);
            CHECK(sv_cmd(p.b) == 9);
            CHECK(memcmp(before, &pl, sizeof(pl)) == 0);
        }
        /* the slot right after the last one, then the first and last ones */
        memset(&pl, 0, sizeof(pl));
        Packet past(k.sv);
        put_u32(past.b + 1, (unsigned)k.slots);
        put_u16(past.b + 5, 1234);
        sv_cmd(past.b);
        static const unsigned char zero[sizeof(pl)] = {};
        CHECK(memcmp(zero, &pl, sizeof(pl)) == 0);
        const int ends[] = {0, k.slots - 1};
        for (int slot : ends) {
            Packet p(k.sv);
            put_u32(p.b + 1, (unsigned)slot);
            put_u16(p.b + 5, 1234);
            put_u16(p.b + 7, 77);
            sv_cmd(p.b);
        }
        int *nr = k.sv == SV_SETCHAR_ITEM ? pl.item : k.sv == SV_SETCHAR_WORN ? pl.worn : pl.spell;
        int *second = k.sv == SV_SETCHAR_ITEM ? pl.item_p : k.sv == SV_SETCHAR_WORN ? pl.worn_p : nullptr;
        CHECK(nr[0] == 1234);
        CHECK(nr[k.slots - 1] == 1234);
        if (second) {
            CHECK(second[0] == 77);
            CHECK(second[k.slots - 1] == 77);
        } else {
            CHECK(pl.active[0] == 77);
            CHECK(pl.active[19] == 77);
        }
    }
}

TEST_CASE("protocol: SV_SETMAP keeps a character's speed and animation row inside engine.c's tables")
{
    /* ch_speed indexes speedtab[20][20] and ch_stat_off stattab[11]; any
       byte was taken (the server sends 0..19 and 0..10) */
    static struct cmap tiles[TILEX * TILEY];
    map = tiles;
    auto send = [](int tile, int stat_off, int speed) {
        Packet p(SV_SETMAP);
        p.b[1] = 32 | 64;
        put_u16(p.b + 2, (unsigned)tile);
        put_u16(p.b + 4, 1000); /* ch_sprite */
        p.b[6] = 1;             /* ch_status */
        p.b[7] = (unsigned char)stat_off;
        put_u16(p.b + 8, 5);  /* ch_nr */
        put_u16(p.b + 10, 6); /* ch_id */
        p.b[12] = (unsigned char)speed;
        CHECK(sv_cmd(p.b) == 13);
    };
    send(100, 10, 19);
    CHECK(map[100].ch_stat_off == 10);
    CHECK(map[100].ch_speed == 19);
    send(101, 11, 20);
    CHECK(map[101].ch_stat_off == 0);
    CHECK(map[101].ch_speed == 0);
    send(102, 255, 255);
    CHECK(map[102].ch_stat_off == 0);
    CHECK(map[102].ch_speed == 0);
    CHECK(map[102].ch_sprite == 1000);
    map = nullptr;
}

TEST_CASE("protocol: an SV_EXIT at login with an unknown reason says so")
{
    /* the unknown-reason text was overwritten by logout_reason[reason],
       read with any number the packet held */
    const unsigned bad[] = {15, 100, 0x7fffffff, 0xffffffff};
    for (unsigned reason : bad) {
        Packet p(SV_EXIT);
        put_u32(p.b + 1, reason);
        last_status[0] = 0;
        CHECK(so_login(p.b) == -1);
        CHECK(std::string(last_status) == "STATUS: Server demands exit:\nunknown reason");
    }
    Packet p(SV_EXIT);
    put_u32(p.b + 1, 9);
    CHECK(so_login(p.b) == -1);
    CHECK(std::string(last_status) == "STATUS: Server demands exit:\nServer is being shutdown.");
}

TEST_CASE("protocol: SV_TICK keeps the tick counter inside speedtab's 20 columns")
{
    /* ctick indexes speedtab[speed][ctick]; the server counts 0..19 */
    const int cases[][2] = {{0, 0}, {19, 19}, {20, 0}, {255, 0}};
    for (const auto &c : cases) {
        Packet p(SV_TICK);
        p.b[1] = (unsigned char)c[0];
        CHECK(sv_cmd(p.b) == 2);
        CHECK(ctick == c[1]);
    }
}

TEST_CASE("protocol: a long SV_LOG line is logged as text, never as a format")
{
    /* after 34 log packets without a newline sv_log() logs what it has; it
       passed the server's text to xlog() as the format string, so "%s" or
       "%n" in it read or wrote through whatever lay on the stack */
    for (int n = 0; n < 34; n++) {
        Packet p(SV_LOG0);
        memcpy(p.b + 1, "%s%s%s%s%s%s%s%", 15);
        CHECK(sv_cmd(p.b) == 16);
    }
    REQUIRE(last_xlog_format != nullptr);
    CHECK(std::string(last_xlog_format) == "%s");
}
