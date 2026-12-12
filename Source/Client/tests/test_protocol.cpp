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
 * Client unit tests for the server packet parser (net/connection.cpp and server_packets.cpp, linked as
 * it is): what a broken or hostile server can send must be rejected, not
 * followed. The few things protocol.cpp uses from the rest of the client are
 * stubbed here; what the handlers write lands in the stub globals below.
 */
#include "doctest.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

#include "core/compat.h"
#include "core/common.h"
#include "core/client.h"
#include "Common/packet.h"
#include "platform/platform.h"
#include "platform/socket.h"
#include "platform/sound.h"
#include "net/server_packets.h"
#include "platform/system.h"
#include "app/app.h"
#include "app/client_root.h"

int sv_cmd(unsigned char *buf);
unsigned int xcrypt(unsigned int val);

/* the client's state protocol.cpp reads and writes (engine.cpp, input.cpp, main.cpp) */

/* what protocol.cpp calls; nothing here is about drawing or the network */
static std::string recorded; /* what the stubs below were asked, in order */
void add_look(unsigned short nr, char *name, unsigned short id)
{
    recorded += "look " + std::to_string(nr) + " " + name + " " + std::to_string(id) + "\n";
}
void do_msg(void)
{}
void engine_tick(void)
{}
void setup_close(void)
{}
static char last_motd[256];
void setup_motd(const char *text)
{
    snprintf(last_motd, sizeof(last_motd), "%s", text);
}
static char last_status[256];
void setup_status(const char *text)
{
    snprintf(last_status, sizeof(last_status), "%s", text);
}
void sort_skills(void)
{}
void tlog(char *text, char font)
{
    recorded += "tlog " + std::to_string(font) + " " + text + "\n";
}
static const char *last_xlog_format;
void xlog(char level, const char *format, ...)
{
    last_xlog_format = format;
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    recorded += "xlog " + std::to_string(level) + " " + text + "\n";
}
namespace {

/* the current folder is a fresh temporary one while it lives (SV_NEWPLAYER
   saves merc.dat) */
struct TempDir {
    std::filesystem::path old, dir;
    TempDir()
    {
        char tmpl[] = "/tmp/merc-client-test-XXXXXX";
        REQUIRE(mkdtemp(tmpl));
        dir = tmpl;
        old = std::filesystem::current_path();
        std::filesystem::current_path(dir);
    }
    ~TempDir()
    {
        std::error_code ec;
        std::filesystem::current_path(old, ec);
        std::filesystem::remove_all(dir, ec);
    }
};

/* one packet, the rest of a 64-byte buffer zero (sv_cmd may read a few
   bytes past a short packet, as on the real tick buffer) */
struct Packet {
    unsigned char b[64] = {};
    explicit Packet(int kind)
    {
        b[0] = (unsigned char)kind;
    }
};

/* the connection while it lives: records the first 16-byte packets sent */
struct TestSocket final : Socket {
    unsigned char sent[4][16] = {}; /* what the client sends back, in order */
    int sent_count = 0;

    TestSocket()
    {
        app().socket = this;
    }
    ~TestSocket() override
    {
        app().socket = nullptr;
    }
    int init(void) override
    {
        return 0;
    }
    int parse_ip(const char *, uint32_t *addr) override
    {
        *addr = 0;
        return 0;
    }
    int lookup(const char *, uint32_t *addr) override
    {
        *addr = 0;
        return 0;
    }
    int connect(uint32_t, int) override
    {
        return 0;
    }
    int send(const void *buf, int len) override
    {
        if (sent_count < 4 && len == 16) {
            memcpy(sent[sent_count], buf, 16);
        }
        sent_count++;
        return len;
    }
    int recv(void *, int) override
    {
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

/* the system services while it lives: no machine ID yet, nothing saved */
struct TestSystem final : System {
    TestSystem()
    {
        app().system = this;
    }
    ~TestSystem() override
    {
        app().system = nullptr;
    }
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
            memset(&client().world.pl, 0x5a, sizeof(client().world.pl));
            static unsigned char before[sizeof(client().world.pl)];
            memcpy(before, &client().world.pl, sizeof(client().world.pl));
            Packet p(k.sv);
            put_u32(p.b + 1, (unsigned)slot);
            put_u16(p.b + 5, 1234);
            put_u16(p.b + 7, 77);
            CHECK(sv_cmd(p.b) == 9);
            CHECK(memcmp(before, &client().world.pl, sizeof(client().world.pl)) == 0);
        }
        /* the slot right after the last one, then the first and last ones */
        memset(&client().world.pl, 0, sizeof(client().world.pl));
        Packet past(k.sv);
        put_u32(past.b + 1, (unsigned)k.slots);
        put_u16(past.b + 5, 1234);
        sv_cmd(past.b);
        static const unsigned char zero[sizeof(client().world.pl)] = {};
        CHECK(memcmp(zero, &client().world.pl, sizeof(client().world.pl)) == 0);
        const int ends[] = {0, k.slots - 1};
        for (int slot : ends) {
            Packet p(k.sv);
            put_u32(p.b + 1, (unsigned)slot);
            put_u16(p.b + 5, 1234);
            put_u16(p.b + 7, 77);
            sv_cmd(p.b);
        }
        int *nr = k.sv == SV_SETCHAR_ITEM   ? client().world.pl.item
                  : k.sv == SV_SETCHAR_WORN ? client().world.pl.worn
                                            : client().world.pl.spell;
        int *second = k.sv == SV_SETCHAR_ITEM   ? client().world.pl.item_p
                      : k.sv == SV_SETCHAR_WORN ? client().world.pl.worn_p
                                                : nullptr;
        CHECK(nr[0] == 1234);
        CHECK(nr[k.slots - 1] == 1234);
        if (second) {
            CHECK(second[0] == 77);
            CHECK(second[k.slots - 1] == 77);
        } else {
            CHECK(client().world.pl.active[0] == 77);
            CHECK(client().world.pl.active[19] == 77);
        }
    }
}

TEST_CASE("protocol: SV_SETMAP keeps a character's speed and animation row inside engine.cpp's tables")
{
    /* ch_speed indexes speedtab[20][20] and ch_stat_off stattab[11]; any
       byte was taken (the server sends 0..19 and 0..10) */
    static struct cmap tiles[TILEX * TILEY];
    client().world.map = tiles;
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
    CHECK(client().world.map[100].ch_stat_off == 10);
    CHECK(client().world.map[100].ch_speed == 19);
    send(101, 11, 20);
    CHECK(client().world.map[101].ch_stat_off == 0);
    CHECK(client().world.map[101].ch_speed == 0);
    send(102, 255, 255);
    CHECK(client().world.map[102].ch_stat_off == 0);
    CHECK(client().world.map[102].ch_speed == 0);
    CHECK(client().world.map[102].ch_sprite == 1000);
    client().world.map = nullptr;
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
        CHECK(client().net.login_packet(p.b) == -1);
        CHECK(std::string(last_status) == "STATUS: Server demands exit:\nunknown reason");
    }
    Packet p(SV_EXIT);
    put_u32(p.b + 1, 9);
    CHECK(client().net.login_packet(p.b) == -1);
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
        CHECK(client().world.ctick == c[1]);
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

TEST_CASE("protocol: login, SV_CHALLENGE is answered with the client's version, race and machine ID")
{
    Packet p(SV_CHALLENGE);
    put_u32(p.b + 1, 0x12345678);
    TestSocket net;
    TestSystem sys;
    client().login.race_template = 4;
    CHECK(client().net.login_packet(p.b) == 0);
    REQUIRE(net.sent_count == 2);
    CHECK(net.sent[0][0] == CL_CHALLENGE);
    CHECK(get_u32(net.sent[0] + 1) == xcrypt(0x12345678));
    CHECK(get_u32(net.sent[0] + 5) == VERSION);
    CHECK(get_u32(net.sent[0] + 9) == 4);
    CHECK(net.sent[1][0] == CL_CMD_UNIQUE);
    CHECK(get_u32(net.sent[1] + 1) == 0); /* TestSystem: no machine ID yet */
}

TEST_CASE("protocol: login, SV_NEWPLAYER and SV_LOGIN_OK end the login")
{
    TempDir t; /* SV_NEWPLAYER saves the new key in merc.dat */
    Packet p(SV_NEWPLAYER);
    put_u32(p.b + 1, 1234);
    put_u32(p.b + 5, 0xdeadbeef);
    put_u32(p.b + 9, 0xcafef00d);
    p.b[13] = 0x07, p.b[14] = 0x0e, p.b[15] = 0x02;
    CHECK(client().net.login_packet(p.b) == 1);
    CHECK(client().settings.okey.usnr == 1234);
    CHECK(client().settings.okey.pass1 == 0xdeadbeef);
    CHECK(client().settings.okey.pass2 == 0xcafef00d);
    CHECK(client().net.ser_ver == 0x020e07);
    CHECK(std::filesystem::exists("merc.dat"));

    Packet ok(SV_LOGIN_OK);
    put_u32(ok.b + 1, 0x020e07);
    client().net.ser_ver = 0;
    CHECK(client().net.login_packet(ok.b) == 1);
    CHECK(client().net.ser_ver == 0x020e07);
}

TEST_CASE("protocol: login, SV_CAP shows the queue place, any numbers fit")
{
    const int places[][2] = {{3, 10}, {(int)0x80000000, (int)0x80000000}, {0x7fffffff, -1}};
    for (const auto &q : places) {
        Packet p(SV_CAP);
        put_u32(p.b + 1, (unsigned)q[0]);
        put_u32(p.b + 5, (unsigned)q[1]);
        CHECK(client().net.login_packet(p.b) == 0);
        char want[64];
        snprintf(want, sizeof(want), "Your place in queue: %d. Priority: %d.", q[0], q[1]);
        CHECK(std::string(last_status).find(want) != std::string::npos);
    }
}

TEST_CASE("protocol: login, the message of the day is 8 x 15 bytes and always ends")
{
    /* SV_MOD1..8 fill a static 256-byte buffer, SV_MOD8 shows it: with no
       NUL in any packet the text is exactly 120 characters */
    for (int part = 0; part < 8; part++) {
        Packet p(SV_MOD1 + part);
        memset(p.b + 1, 'a' + part, 15);
        CHECK(client().net.login_packet(p.b) == 0);
    }
    CHECK(strlen(last_motd) == 120);
    CHECK(last_motd[0] == 'a');
    CHECK(last_motd[119] == 'h');
    /* unknown login packets are ignored */
    Packet other(200);
    CHECK(client().net.login_packet(other.b) == 0);
}

namespace {

/* the sounds the packets ask for */
struct TestSound final : Sound {
    TestSound()
    {
        app().sound = this;
    }
    ~TestSound() override
    {
        app().sound = nullptr;
    }
    int init(void) override
    {
        return 0;
    }
    int play(const char *file, int vol, int pan) override
    {
        recorded += std::string("sound ") + file + " " + std::to_string(vol) + " " + std::to_string(pan) + "\n";
        return 0;
    }
};

struct Digest {
    uint64_t h = 1469598103934665603ull;
    void bytes(const void *p, size_t n)
    {
        for (size_t i = 0; i < n; i++) {
            h = (h ^ ((const unsigned char *)p)[i]) * 1099511628211ull;
        }
    }
    template <class T> void value(const T &v)
    {
        bytes(&v, sizeof(v));
    }
};

} // namespace

TEST_CASE("protocol: every server packet code maps its bytes to the same state (digest)")
{
    /* each code gets 64 packets of mostly-zero, small and a few full-range
       bytes, so slot numbers, flags and lengths reach their valid branches
       as well as their rejected ones; the state every one leaves is folded
       (return value, the player, the map, the looks, the connection's
       between-packet state, what the stubs were asked) */
    TempDir t;
    TestSystem sys;
    TestSocket net;
    TestSound sound;
    static struct cmap tiles[TILEX * TILEY];
    memset(tiles, 0, sizeof(tiles));
    client().world.map = tiles;
    memset(&client().world.pl, 0, sizeof(client().world.pl));
    memset(&client().world.look, 0, sizeof(client().world.look));
    memset(&client().world.shop, 0, sizeof(client().world.shop));
    client().net = Connection{};
    client().world.show_look = client().world.show_shop = 0;
    client().world.ctick = client().world.load = 0;
    client().screen.look_timer = 0;
    client().logout.do_exit = 0;
    recorded.clear();

    uint32_t seed = 12345;
    auto next = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 16;
    };
    Digest d;
    for (int code = 1; code < 256; code++) {
        if (code == SV_IGNORE) {
            continue; /* its log line holds the clock; its return value is pinned above */
        }
        for (int round = 0; round < 64; round++) {
            Packet p(code);
            for (int i = 1; i < 16; i++) {
                unsigned r = next() % 100;
                p.b[i] = r < 50 ? 0 : r < 90 ? (unsigned char)(1 + next() % 20) : r < 95 ? 0xff : (unsigned char)next();
            }
            const int ret = sv_cmd(p.b);
            d.value(ret);
            d.bytes(&client().world.pl, sizeof(client().world.pl));
            d.bytes(tiles, sizeof(tiles));
            d.bytes(&client().world.look, sizeof(client().world.look));
            d.bytes(&client().world.shop, sizeof(client().world.shop));
            d.value(client().world.show_look);
            d.value(client().world.show_shop);
            d.value(client().world.ctick);
            d.value(client().world.load);
            d.value(client().screen.look_timer);
            d.value(client().logout.do_exit);
            d.bytes(&client().net.tmplook, sizeof(client().net.tmplook));
            d.value(client().net.lastn);
            d.value(client().net.log_cnt);
            d.bytes(client().net.log_text, sizeof(client().net.log_text));
            d.value(client().net.unique1);
            d.value(client().net.unique2);
            d.value(client().net.ignore_got);
            d.bytes(recorded.data(), recorded.size());
            recorded.clear();
        }
    }
    client().world.map = nullptr;
    char hex[32];
    snprintf(hex, sizeof(hex), "%016llx", (unsigned long long)d.h);
    CHECK(std::string(hex) == "bd63fbebd02f4492");
}

TEST_CASE("protocol: xcrypt answers the challenge with these values")
{
    /* the challenge's answer: the server computes the same from its table;
       every byte of the value picks a table entry */
    Digest d;
    uint32_t v = 0x9e3779b9;
    for (int i = 0; i < 64; i++) {
        v = v * 1664525u + 1013904223u;
        d.value(xcrypt(v));
    }
    char hex[32];
    snprintf(hex, sizeof(hex), "%016llx", (unsigned long long)d.h);
    CHECK(std::string(hex) == "330a0330fecae961");
}

TEST_CASE("protocol: SV_EXIT names reasons 1..12 and calls any other unknown")
{
    for (unsigned reason = 0; reason < 16; reason++) {
        Packet p(SV_EXIT);
        put_u32(p.b + 1, reason);
        recorded.clear();
        CHECK(sv_cmd(p.b) == 16);
        const std::string want = reason >= 1 && reason <= 12 ? std::string("xlog 1 EXIT: ") + logout_reason[reason]
                                                             : std::string("xlog 1 EXIT: Reason unknown.");
        CHECK(recorded == "xlog 1  \n" + want + "\n");
    }
}

TEST_CASE("protocol: a slot, tile or skill number at the end of its array is refused")
{
    /* the numbers one past the last element wrote just outside the arrays */
    static struct cmap tiles[TILEX * TILEY + 1];
    memset(tiles, 0, sizeof(tiles));
    client().world.map = tiles;
    const struct cmap canary = tiles[TILEX * TILEY];
    /* SV_SETMAP with an explicit tile number */
    Packet map(SV_SETMAP);
    map.b[1] = 1;
    put_u16(map.b + 2, TILEX * TILEY);
    put_u16(map.b + 4, 4321);
    CHECK(sv_cmd(map.b) == -1);
    CHECK(memcmp(&canary, &tiles[TILEX * TILEY], sizeof(canary)) == 0);
    put_u16(map.b + 2, TILEX * TILEY - 1);
    CHECK(sv_cmd(map.b) == 6);
    CHECK(tiles[TILEX * TILEY - 1].ba_sprite == 4321);
    /* SV_SETMAP3 (the light of 2 tiles per byte) */
    Packet light(SV_SETMAP3);
    put_u16(light.b + 1, TILEX * TILEY);
    CHECK(sv_cmd(light.b) == -1);
    /* the pairs start at tile n+2: 1154 is written (with 1153), 1156 is past the map */
    put_u16(light.b + 1, TILEX * TILEY - 4);
    memset(light.b + 3, 0x77, 20);
    sv_cmd(light.b);
    CHECK(tiles[TILEX * TILEY - 3].light == 7);
    CHECK(tiles[TILEX * TILEY - 2].light == 7);
    CHECK(tiles[TILEX * TILEY - 1].light == 0);
    CHECK(memcmp(&canary, &tiles[TILEX * TILEY], sizeof(canary)) == 0);
    client().world.map = nullptr;

    /* SV_SETCHAR_SKILL: 0..MAXSKILL-1 */
    memset(&client().world.pl, 0x5a, sizeof(client().world.pl));
    static unsigned char before[sizeof(client().world.pl)];
    memcpy(before, &client().world.pl, sizeof(before));
    Packet skill(SV_SETCHAR_SKILL);
    skill.b[1] = MAXSKILL;
    memset(skill.b + 2, 1, 6);
    CHECK(sv_cmd(skill.b) == 8);
    CHECK(memcmp(before, &client().world.pl, sizeof(before)) == 0);
    skill.b[1] = MAXSKILL - 1;
    sv_cmd(skill.b);
    CHECK(client().world.pl.skill[MAXSKILL - 1][0] == 1);
}

TEST_CASE("protocol: the name's three pieces are 15, 15 and 10 bytes; the third also sets the race")
{
    TempDir t; /* the third piece saves merc.dat */
    memset(client().world.pl.name, 'Z', sizeof(client().world.pl.name));
    Packet a(SV_SETCHAR_NAME1), b(SV_SETCHAR_NAME2), c(SV_SETCHAR_NAME3);
    memset(a.b + 1, 'a', 16);
    memset(b.b + 1, 'b', 16);
    memset(c.b + 1, 'c', 10);
    c.b[10] = 0; /* the server ends the name */
    put_u32(c.b + 11, 0x04030201);
    c.b[11] = 1, c.b[12] = 2, c.b[13] = 3, c.b[14] = 4;
    CHECK(sv_cmd(a.b) == 16);
    CHECK(client().world.pl.name[14] == 'a');
    CHECK(client().world.pl.name[15] == 'Z');
    CHECK(sv_cmd(b.b) == 16);
    CHECK(client().world.pl.name[15] == 'b');
    CHECK(client().world.pl.name[29] == 'b');
    CHECK(client().world.pl.name[30] == 'Z');
    CHECK(sv_cmd(c.b) == 16);
    CHECK(client().world.pl.name[30] == 'c');
    CHECK(client().world.pl.name[38] == 'c');
    CHECK(client().world.pl.name[39] == 0);
    CHECK(client().settings.okey.race == 0x04030201);
}

TEST_CASE("protocol: SV_LOOK6 opens the shop only with its last window of items")
{
    client().net = Connection{};
    memset(&client().world.shop, 0, sizeof(client().world.shop));
    client().world.show_shop = 0;
    Packet first(SV_LOOK6);
    first.b[1] = 0;
    CHECK(sv_cmd(first.b) == 16);
    CHECK(client().world.show_shop == 0);
    for (int s : {60, 61}) {
        Packet last(SV_LOOK6);
        last.b[1] = (unsigned char)s;
        put_u16(last.b + 2, 77);
        put_u32(last.b + 4, 99);
        CHECK(sv_cmd(last.b) == 16);
        CHECK(client().world.show_shop == 1);
        CHECK(client().world.shop.item[s] == 77);
        CHECK(client().world.shop.price[s] == 99);
        client().world.show_shop = 0;
    }
}

TEST_CASE("protocol: a long chat line that never ends is logged whole, then the next line starts clean")
{
    client().net = Connection{};
    recorded.clear();
    for (int n = 0; n < 34; n++) {
        Packet p(SV_LOG0);
        memset(p.b + 1, 'a', 15);
        sv_cmd(p.b);
    }
    CHECK(recorded == "xlog 0 sv_log(): client().net.log_cnt too big!\nxlog 1 " + std::string(510, 'a') + "\n");
    recorded.clear();
    Packet line(SV_LOG1);
    memcpy(line.b + 1, "hi\n", 3);
    sv_cmd(line.b);
    CHECK(recorded == "tlog 1 hi\n");
}

TEST_CASE("protocol: SV_IGNORE counts what it skips and reports every 18th")
{
    client().net = Connection{};
    recorded.clear();
    for (int n = 0; n < 18; n++) {
        Packet p(SV_IGNORE);
        put_u32(p.b + 1, 1000000);
        CHECK(sv_cmd(p.b) == 1000000);
    }
    CHECK(client().net.ignore_got == 18000000);
    CHECK(client().net.ignore_cnt == 0);
    /* 18000000 bytes in one second (a clock tick in between makes it two, the same text only
       when the test is slower than that: both are accepted as "tps=17578.12K/s") */
    CHECK(recorded == "xlog 3 ignore=1000000, client().net.ignore_got=18000000, tps=17578.12K/s\n");
    Packet p(SV_IGNORE);
    put_u32(p.b + 1, 5);
    sv_cmd(p.b);
    CHECK(client().net.ignore_cnt == 1);
}
