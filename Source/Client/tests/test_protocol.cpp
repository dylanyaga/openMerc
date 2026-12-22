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
#include "Common/envelope.h"
#include "net/connection.h"
#include "Common/legacy_codes.h"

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
   saves merc.toml) */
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

/* one packet, the rest of a 512-byte buffer zero (sv_cmd may read a few
   bytes past a short packet, as on the real tick buffer) */
struct Packet {
    unsigned char b[512] = {}; /* room for the longest framed message (SV_PROTO) */
    explicit Packet(int kind)
    {
        b[0] = (unsigned char)kind;
    }
};

/* the connection while it lives: records the first 16-byte packets sent */
struct TestSocket final : Socket {
    unsigned char sent[4][16] = {}; /* what the client sends back, in order (16-byte sends) */
    int sent_count = 0;
    std::string everything; /* every byte sent, whatever the sends' sizes */
    std::string inbound;    /* what recv hands out, in order */
    size_t inbound_at = 0;
    bool closes = false; /* the server closes the connection after inbound */
    bool reached = true; /* connect finds the server */
    int close_count = 0;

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
        return reached ? 0 : -1;
    }
    int send(const void *buf, int len) override
    {
        everything.append((const char *)buf, len);
        if (sent_count < 4 && len == 16) {
            memcpy(sent[sent_count], buf, 16);
        }
        sent_count++;
        return len;
    }
    int recv(void *buf, int len) override
    {
        if (inbound_at >= inbound.size()) {
            return closes ? 0 : again;
        }
        int n = (int)std::min<size_t>(len, inbound.size() - inbound_at);
        memcpy(buf, inbound.data() + inbound_at, n);
        inbound_at += n;
        return n;
    }
    void set_nonblocking(void) override
    {}
    void close(void) override
    {
        close_count++;
    }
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

namespace {

/* a LoginResult as the server sends it */
merc_Envelope result(merc_LoginResult_Status status)
{
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_login_result_tag;
    e.body.login_result.status = status;
    return e;
}

/* a message as the server frames it */
std::string framed(const merc_Envelope &e)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    size_t n = envelope_encode(e, SV_PROTO, buf, sizeof(buf));
    REQUIRE(n);
    return std::string((const char *)buf, n);
}

} // namespace

TEST_CASE("protocol: a refusal at login with an unknown reason says so")
{
    /* the unknown-reason text was overwritten by logout_reason[reason],
       read with any number the message held */
    const unsigned bad[] = {0, 15, 100, 0x7fffffff, 0xffffffff};
    for (unsigned reason : bad) {
        merc_Envelope e = result(merc_LoginResult_Status_STATUS_REFUSED);
        e.body.login_result.exit_reason = (merc_LoginResult_ExitReason)reason;
        last_status[0] = 0;
        CHECK(client().net.login_message(e) == -1);
        CHECK(std::string(last_status) == "STATUS: Server demands exit:\nunknown reason");
    }
    merc_Envelope e = result(merc_LoginResult_Status_STATUS_REFUSED);
    e.body.login_result.exit_reason = merc_LoginResult_ExitReason_EXIT_SHUTDOWN;
    CHECK(client().net.login_message(e) == -1);
    CHECK(std::string(last_status) == "STATUS: Server demands exit:\nServer is being shutdown.");
}

TEST_CASE("protocol: a refusal while playing ends the game with its reason")
{
    merc_Envelope e = result(merc_LoginResult_Status_STATUS_REFUSED);
    e.body.login_result.exit_reason = merc_LoginResult_ExitReason_EXIT_SHUTDOWN;
    std::string m = framed(e);
    Packet p(0);
    memcpy(p.b, m.data(), m.size());
    client().logout.do_exit = 0;
    CHECK(sv_cmd(p.b) == (int)m.size());
    CHECK(client().logout.do_exit == 1);

    /* the same bytes with a length no message has, or damaged, are refused */
    client().logout.do_exit = 0;
    put_u16(p.b + 1, 65535);
    CHECK(sv_cmd(p.b) == -1);
    put_u16(p.b + 1, 3);
    memset(p.b + 3, 0xff, 3);
    CHECK(sv_cmd(p.b) == -1);
    CHECK(client().logout.do_exit == 0);
}

TEST_CASE("protocol: login, a Challenge is answered and shows the message of the day")
{
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_challenge_tag;
    e.body.challenge.challenge = 0x12345678;
    memset(e.body.challenge.motd, 'a', 120);
    TestSocket net;
    TestSystem sys;
    CHECK(client().net.login_message(e) == 0);

    CHECK(strlen(last_motd) == 120);
    REQUIRE(net.everything.size() > ENVELOPE_HEADER);
    CHECK((unsigned char)net.everything[0] == CL_PROTO);
    merc_Envelope answer;
    REQUIRE(envelope_decode((const unsigned char *)net.everything.data() + ENVELOPE_HEADER,
                            net.everything.size() - ENVELOPE_HEADER, answer));
    CHECK(answer.which_body == merc_Envelope_challenge_answer_tag);
    CHECK(answer.body.challenge_answer.answer == xcrypt(0x12345678));

    /* a message of another kind is ignored */
    merc_Envelope hello = merc_Envelope_init_zero;
    hello.which_body = merc_Envelope_hello_tag;
    CHECK(client().net.login_message(hello) == 0);
}

TEST_CASE("protocol: login, a new character and an old one end the login")
{
    TempDir t; /* a new character saves its keys in merc.toml */
    TestSystem sys;
    merc_Envelope e = result(merc_LoginResult_Status_STATUS_NEW_CHARACTER);
    e.body.login_result.cn = 1234;
    e.body.login_result.pass1 = 0xdeadbeef;
    e.body.login_result.pass2 = 0xcafef00d;
    e.body.login_result.server_version = 0x020e07;
    CHECK(client().net.login_message(e) == 1);
    CHECK(client().settings.okey.usnr == 1234);
    CHECK(client().settings.okey.pass1 == 0xdeadbeef);
    CHECK(client().settings.okey.pass2 == 0xcafef00d);
    CHECK(client().net.ser_ver == 0x020e07);
    CHECK(std::filesystem::exists("merc.toml"));

    merc_Envelope ok = result(merc_LoginResult_Status_STATUS_OK);
    ok.body.login_result.server_version = 0x020e08;
    CHECK(client().net.login_message(ok) == 1);
    CHECK(client().net.ser_ver == 0x020e08);
}

TEST_CASE("protocol: login, the machine ID the server assigns is kept once")
{
    unsigned saved1 = 0, saved2 = 0;
    struct Keeper final : System {
        unsigned *a, *b;
        Keeper(unsigned *x, unsigned *y) : a(x), b(y)
        {
            app().system = this;
        }
        ~Keeper() override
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
        void save_unique(unsigned int u1, unsigned int u2) override
        {
            *a = u1;
            *b = u2;
        }
    } keeper(&saved1, &saved2);
    TempDir t;
    client().net.unique1 = client().net.unique2 = 0;
    merc_Envelope ok = result(merc_LoginResult_Status_STATUS_OK);
    ok.body.login_result.unique_id = 0x1122334455667788ull;
    CHECK(client().net.login_message(ok) == 1);
    CHECK(saved1 == 0x55667788);
    CHECK(saved2 == 0x11223344);

    /* one it already has is not replaced */
    ok.body.login_result.unique_id = 5;
    CHECK(client().net.login_message(ok) == 1);
    CHECK(saved1 == 0x55667788);
    CHECK(saved2 == 0x11223344);
}

TEST_CASE("protocol: login, a full server shows the queue place, any numbers fit")
{
    const unsigned places[][2] = {{3, 10}, {0x80000000u, 0x80000000u}, {0x7fffffff, 0xffffffff}};
    for (const auto &q : places) {
        merc_Envelope e = result(merc_LoginResult_Status_STATUS_QUEUED);
        e.body.login_result.queue_place = q[0];
        e.body.login_result.queue_priority = q[1];
        CHECK(client().net.login_message(e) == 0);
        char want[64];
        snprintf(want, sizeof(want), "Your place in queue: %d. Priority: %d.", (int)q[0], (int)q[1]);
        CHECK(std::string(last_status).find(want) != std::string::npos);
    }
}

TEST_CASE("protocol: login, connect_thread sends one Hello and follows the server's messages")
{
    TempDir t;
    TestSystem sys;
    TestSocket net;
    merc_Envelope challenge = merc_Envelope_init_zero;
    challenge.which_body = merc_Envelope_challenge_tag;
    challenge.body.challenge.challenge = 777;
    strcpy(challenge.body.challenge.motd, "Live long!");
    merc_Envelope ok = result(merc_LoginResult_Status_STATUS_OK);
    net.inbound = framed(challenge) + framed(ok);

    client().net = Connection{};
    client().settings.okey.usnr = 4711;
    client().settings.okey.pass1 = 0xdeadbeef;
    client().settings.okey.pass2 = 0x12345678;
    client().login.race_template = 4;
    strcpy(client().login.passwd, "secret");
    snprintf(app().server.host, sizeof(app().server.host), "127.0.0.1");
    Connection::connect_thread(nullptr);

    /* a Hello, then the answer to the challenge */
    const unsigned char *p = (const unsigned char *)net.everything.data();
    size_t have = net.everything.size();
    int size = envelope_frame_size(p, have);
    REQUIRE(size > 0);
    merc_Envelope hello;
    REQUIRE(envelope_decode(p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, hello));
    CHECK(hello.which_body == merc_Envelope_hello_tag);
    CHECK(hello.body.hello.protocol_version == (unsigned)merc_Protocol_PROTOCOL_VERSION);
    CHECK(hello.body.hello.client_build == VERSION);
    CHECK(hello.body.hello.new_character == false);
    CHECK(hello.body.hello.race == 4);
    CHECK(hello.body.hello.cn == 4711);
    CHECK(hello.body.hello.pass1 == 0xdeadbeef);
    CHECK(hello.body.hello.pass2 == 0x12345678);
    CHECK(std::string(hello.body.hello.password) == "secret");
    CHECK(hello.body.hello.unique_id == 0);

    merc_Envelope answer;
    REQUIRE(have > (size_t)size + ENVELOPE_HEADER);
    REQUIRE(envelope_decode(p + size + ENVELOPE_HEADER, have - size - ENVELOPE_HEADER, answer));
    CHECK(answer.body.challenge_answer.answer == xcrypt(777));
    CHECK(client().net.status == 1);
    CHECK(std::string(last_motd) == "Live long!");

    /* no old character: a new one is asked for */
    client().net = Connection{};
    client().settings.okey.usnr = 0;
    net.everything.clear();
    net.inbound = framed(ok);
    net.inbound_at = 0;
    Connection::connect_thread(nullptr);
    REQUIRE(envelope_decode((const unsigned char *)net.everything.data() + ENVELOPE_HEADER,
                            net.everything.size() - ENVELOPE_HEADER, hello));
    CHECK(hello.body.hello.new_character == true);

    /* a server that closes the connection or sends something else ends the login at once */
    client().net = Connection{};
    net.everything.clear();
    net.inbound = "not a message at all";
    net.inbound_at = 0;
    Connection::connect_thread(nullptr);
    CHECK(client().net.status == 0);
    CHECK(std::string(last_status).find("ERROR") != std::string::npos);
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

TEST_CASE("protocol: a framed Log message is a chat line, a long one comes in pieces")
{
    client().net = Connection{};
    recorded.clear();
    auto send = [&](const std::string &text, int font, bool more) {
        merc_Envelope e = merc_Envelope_init_zero;
        e.which_body = merc_Envelope_log_tag;
        e.body.log.font = font;
        snprintf(e.body.log.text, sizeof(e.body.log.text), "%s", text.c_str());
        e.body.log.more = more;
        std::string m = framed(e);
        Packet p(0);
        memcpy(p.b, m.data(), m.size());
        CHECK(sv_cmd(p.b) == (int)m.size());
    };
    send("Hello there.\n", 2, false);
    CHECK(recorded == "tlog 2 Hello there.\n"); /* the text up to the newline */
    recorded.clear();
    send(std::string(120, 'a'), 1, true);
    CHECK(recorded.empty());
    send(std::string(30, 'b') + "\n", 1, false);
    CHECK(recorded == "tlog 1 " + std::string(120, 'a') + std::string(30, 'b') + "\n");
    recorded.clear();
    send("no newline", 3, false); /* the end of the message ends the line */
    CHECK(recorded == "tlog 3 no newline\n");
}

TEST_CASE("protocol: framed look messages show the character's window and open the shop with the last slots")
{
    client().net = Connection{};
    client().world.show_look = client().world.show_shop = 0;
    auto feed = [&](const merc_Envelope &e) {
        std::string m = framed(e);
        Packet p(0);
        memcpy(p.b, m.data(), m.size());
        CHECK(sv_cmd(p.b) == (int)m.size());
    };
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_look_at_tag;
    merc_LookAt &l = e.body.look_at;
    l.worn_count = 14;
    l.worn[2] = 1525;
    l.worn[8] = 1500;
    l.sprite = 5072;
    l.points = 77;
    l.hp = 50;
    l.a_hp = 10;
    l.cn = 1344;
    l.id = 28339;
    snprintf(l.name, sizeof(l.name), "Litan");
    feed(e);
    CHECK(client().world.show_look == 1);
    CHECK(client().world.look.worn[2] == 1525);
    CHECK(client().world.look.worn[8] == 1500);
    CHECK(client().world.look.sprite == 5072);
    CHECK(client().world.look.nr == 1344);
    CHECK(std::string(client().world.look.name) == "Litan");

    /* a shop: the owner's window waits for its slots */
    client().world.show_look = 0;
    l.extended = true;
    l.pl_price = 99;
    l.depot = true;
    feed(e);
    CHECK(client().world.show_look == 0);
    CHECK(client().net.tmplook.nr == (1344 | 0x8000));
    CHECK(client().net.tmplook.pl_price == 99);
    for (int first = 0; first < MAXSHOP; first += 12) {
        CHECK(client().world.show_shop == 0);
        merc_Envelope s = merc_Envelope_init_zero;
        s.which_body = merc_Envelope_look_slots_tag;
        s.body.look_slots.first = first;
        s.body.look_slots.slot_count = (pb_size_t)std::min(12, MAXSHOP - first);
        for (unsigned k = 0; k < s.body.look_slots.slot_count; k++) {
            s.body.look_slots.slot[k].sprite = 100 + first + k;
            s.body.look_slots.slot[k].price = 1000 + first + k;
        }
        feed(s);
    }
    CHECK(client().world.show_shop == 1);
    CHECK(client().world.shop.item[0] == 100);
    CHECK(client().world.shop.price[61] == 1061);
}

TEST_CASE("protocol: a tile's alpha and tint are kept, an alpha past 255 is cut and a tint to 24 bits")
{
    client().net = Connection{};
    static struct cmap tiles[TILEX * TILEY];
    memset(tiles, 0, sizeof(tiles));
    client().world.map = tiles;
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_tiles_tag;
    e.body.tiles.tile_count = 2;
    e.body.tiles.tile[0].index = 5;
    e.body.tiles.tile[0].has_it_alpha = e.body.tiles.tile[0].has_ch_alpha = true;
    e.body.tiles.tile[0].it_alpha = 128;
    e.body.tiles.tile[0].ch_alpha = 100000;
    e.body.tiles.tile[0].has_it_tint = e.body.tiles.tile[0].has_ch_tint = true;
    e.body.tiles.tile[0].it_tint = 0x00ff00;
    e.body.tiles.tile[0].ch_tint = 0xff123456;
    e.body.tiles.tile[0].has_ch_noshadow = true;
    e.body.tiles.tile[0].ch_noshadow = true;
    e.body.tiles.tile[1].index = 6;
    e.body.tiles.tile[1].has_ba_sprite = true; /* a tile without the fields keeps them */
    e.body.tiles.tile[1].ba_sprite = 9;
    tiles[6].it_alpha = 7;
    tiles[6].ch_tint = 0xabcdef;
    std::string m = framed(e);
    Packet p(0);
    memcpy(p.b, m.data(), m.size());
    sv_cmd(p.b);
    CHECK(tiles[5].it_alpha == 128);
    CHECK(tiles[5].ch_alpha == 255);
    CHECK(tiles[5].it_tint == 0x00ff00u);
    CHECK(tiles[5].ch_tint == 0x123456u); /* the bits above the colour are cut */
    CHECK(tiles[5].ch_noshadow == 1);
    CHECK(tiles[6].ch_noshadow == 0);
    CHECK(tiles[6].it_alpha == 7);
    CHECK(tiles[6].ch_tint == 0xabcdefu);
    client().world.map = nullptr;
}

TEST_CASE("protocol: a tile's zone is kept and moves with the window; a zone past 16 bits is dropped")
{
    client().net = Connection{};
    static struct cmap tiles[TILEX * TILEY];
    memset(tiles, 0, sizeof(tiles));
    client().world.map = tiles;
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_tiles_tag;
    e.body.tiles.tile_count = 3;
    e.body.tiles.tile[0].index = 5;
    e.body.tiles.tile[0].has_zone = true;
    e.body.tiles.tile[0].zone = 65535;
    e.body.tiles.tile[1].index = 6;
    e.body.tiles.tile[1].has_zone = true;
    e.body.tiles.tile[1].zone = 65536; /* cannot be a zone */
    e.body.tiles.tile[2].index = 7;
    e.body.tiles.tile[2].has_ba_sprite = true; /* a tile without the field keeps its zone */
    e.body.tiles.tile[2].ba_sprite = 9;
    tiles[7].zone = 3;
    std::string m = framed(e);
    Packet p(0);
    memcpy(p.b, m.data(), m.size());
    CHECK(sv_cmd(p.b) == (int)m.size());
    CHECK(tiles[5].zone == 65535);
    CHECK(tiles[6].zone == 0);
    CHECK(tiles[7].zone == 3);

    merc_Envelope sc = merc_Envelope_init_zero;
    sc.which_body = merc_Envelope_scroll_tag;
    sc.body.scroll.direction = 1; /* left: the tiles move one place right */
    m = framed(sc);
    memcpy(p.b, m.data(), m.size());
    CHECK(sv_cmd(p.b) == (int)m.size());
    CHECK(tiles[6].zone == 65535);
}

TEST_CASE("protocol: the zones' weather is kept per zone and replaced by the next word about it")
{
    client().net = Connection{};
    client().world.zones.clear();
    auto feed = [&](const merc_Envelope &e) {
        std::string m = framed(e);
        Packet p(0);
        memcpy(p.b, m.data(), m.size());
        CHECK(sv_cmd(p.b) == (int)m.size());
    };
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_zone_weather_tag;
    e.body.zone_weather.zone = 1;
    e.body.zone_weather.effect_count = 3;
    e.body.zone_weather.effect[0] = {ZE_FOG, 60};
    e.body.zone_weather.effect[1] = {99, 50}; /* a kind this client does not know */
    e.body.zone_weather.effect[2] = {0, 50};  /* not a kind */
    feed(e);
    CHECK(client().world.zones.strength(1, ZE_FOG) == 60);
    CHECK(client().world.zones.strength(1, 99) == 0);
    CHECK(client().world.zones.strength(1, 0) == 0);
    CHECK(client().world.zones.strength(2, ZE_FOG) == 0);
    CHECK(client().world.zones.size() == 1);

    e.body.zone_weather.effect_count = 1;
    e.body.zone_weather.effect[0] = {ZE_FOG, 400}; /* more than 100 is 100 */
    feed(e);
    CHECK(client().world.zones.strength(1, ZE_FOG) == 100);
    e.body.zone_weather.effect_count = 0; /* the fog lifted */
    feed(e);
    CHECK(client().world.zones.strength(1, ZE_FOG) == 0);

    e.body.zone_weather.zone = 0; /* no such zone */
    feed(e);
    e.body.zone_weather.zone = 65536;
    feed(e);
    CHECK(client().world.zones.size() == 1);
}

TEST_CASE("protocol: a spell kind that appears on a tile with a character starts its picture once")
{
    client().net = Connection{};
    client().world = WorldCopy{};
    static struct cmap tiles[TILEX * TILEY];
    memset(tiles, 0, sizeof(tiles));
    client().world.map = tiles;
    client().world.ticker = 40;
    auto feed = [&](const merc_Envelope &e) {
        std::string m = framed(e);
        Packet p(0);
        memcpy(p.b, m.data(), m.size());
        CHECK(sv_cmd(p.b) == (int)m.size());
    };
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_tiles_tag;
    merc_Tile &a = e.body.tiles.tile[0];
    a.index = 9;
    a.has_who = true;
    a.who = {1344, 1, 0};
    a.has_spell = true;
    a.spell = 1;
    e.body.tiles.tile_count = 1;
    feed(e);
    CHECK(client().world.map[9].spell == 1);
    REQUIRE(client().world.spell_fx.list.size() == 1);
    CHECK(client().world.spell_fx.kind_of(1344) == 1);
    CHECK(client().world.spell_fx.list[0].start == 40);

    /* the same kind again (a resend) does not restart it; gone and back does */
    client().world.ticker = 45;
    feed(e);
    CHECK(client().world.spell_fx.list[0].start == 40);
    a.spell = 0;
    feed(e);
    a.spell = 1;
    feed(e);
    CHECK(client().world.spell_fx.list[0].start == 45);

    /* a kind above 15 arrives whole */
    a.spell = 0;
    feed(e);
    a.spell = 18;
    feed(e);
    CHECK(client().world.map[9].spell == 18);
    CHECK(client().world.spell_fx.kind_of(1344) == 18);

    /* a killing Blast stays on its tile, with nobody there */
    client().world.map[9].x = 100;
    client().world.map[9].y = 200;
    a.spell = 0;
    feed(e);
    a.spell = 22;
    feed(e);
    REQUIRE(client().world.spell_fx.at(100, 200));
    CHECK(client().world.spell_fx.at(100, 200)->kind == 6);
    CHECK(client().world.spell_fx.kind_of(1344) == 18);

    /* where a teleport left is drawn as Recall, again with nobody there */
    a.spell = 0;
    feed(e);
    a.spell = 26;
    feed(e);
    CHECK(client().world.spell_fx.at(100, 200)->kind == 11);

    /* so is an undead the staff killed, as its hit */
    a.spell = 0;
    feed(e);
    a.spell = 29;
    feed(e);
    CHECK(client().world.spell_fx.at(100, 200)->kind == 28);

    /* and a candle worked from afar, as a silver circle */
    a.spell = 0;
    feed(e);
    a.spell = 35;
    feed(e);
    CHECK(client().world.spell_fx.at(100, 200)->kind == 129);

    /* a tile without a character starts nothing */
    client().world.spell_fx = SpellFx{};
    a.index = 10;
    a.spell = 1;
    a.has_who = false;
    feed(e);
    CHECK(client().world.spell_fx.list.empty());
}

TEST_CASE("protocol: framed tiles change only the fields they carry, scroll and origin move the window")
{
    client().net = Connection{};
    static struct cmap tiles[TILEX * TILEY];
    memset(tiles, 0, sizeof(tiles));
    client().world.map = tiles;
    auto feed = [&](const merc_Envelope &e) {
        std::string m = framed(e);
        Packet p(0);
        memcpy(p.b, m.data(), m.size());
        CHECK(sv_cmd(p.b) == (int)m.size());
    };
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_tiles_tag;
    merc_Tile &a = e.body.tiles.tile[0];
    a.index = 5;
    a.has_ba_sprite = true;
    a.ba_sprite = 1234;
    a.has_flags = true;
    a.flags = 0x80000001u;
    a.has_character = true;
    a.character = {777, 3, 99}; /* a status offset past the table is 0 */
    a.has_who = true;
    a.who = {1344, 28339, 25}; /* a speed past the table is 0 */
    merc_Tile &b = e.body.tiles.tile[1];
    b.index = 6;
    b.has_light = true;
    b.light = 9;
    b.has_lamp = true;
    b.lamp = 4;
    b.has_build_flags = true;
    b.build_flags = 0x1234567890ull;
    b.has_injured = b.has_tomb = b.has_death = b.has_emagic = b.has_gmagic = b.has_cmagic = b.has_spell = true;
    b.spell = 273; /* the low 8 bits */
    b.injured = 9; /* past the 4 levels */
    b.tomb = 33;   /* the low 5 bits */
    b.death = 31;
    b.emagic = 5;
    b.gmagic = 15; /* the low 3 bits */
    b.cmagic = 2;
    e.body.tiles.tile_count = 2;
    feed(e);
    struct cmap *m = client().world.map.data();
    CHECK(m[5].ba_sprite == 1234);
    CHECK(m[5].flags == 0x80000001u);
    CHECK(m[5].build_flags == 0);
    CHECK(m[5].ch_sprite == 777);
    CHECK(m[5].ch_status == 3);
    CHECK(m[5].ch_stat_off == 0);
    CHECK(m[5].ch_nr == 1344);
    CHECK(m[5].ch_id == 28339);
    CHECK(m[5].ch_speed == 0);
    CHECK(m[6].light == 9);
    CHECK(m[6].lamp == 4);
    CHECK(m[6].build_flags == 0x1234567890ull);
    CHECK(m[6].injured == 4);
    CHECK(m[6].tomb == 1);
    CHECK(m[6].death == 31);
    CHECK(m[6].emagic == 5);
    CHECK(m[6].gmagic == 7);
    CHECK(m[6].cmagic == 2);
    CHECK(m[6].spell == 17);
    CHECK(m[6].ba_sprite == 0);

    merc_Envelope wd = merc_Envelope_init_zero;
    wd.which_body = merc_Envelope_wind_tag;
    wd.body.wind = {725, 250}; /* a direction past 360 and a strength past 100 are cut to what they can be */
    feed(wd);
    CHECK(client().world.wind.direction == 5);
    CHECK(client().world.wind.strength == 100);
    wd.body.wind = {90, 30};
    feed(wd);
    CHECK(client().world.wind.direction == 90);
    CHECK(client().world.wind.strength == 30);

    merc_Envelope o = merc_Envelope_init_zero;
    o.which_body = merc_Envelope_origin_tag;
    o.body.origin = {-3, 700};
    feed(o);
    CHECK((short)m[0].x == -3);
    CHECK(m[0].y == 700);
    CHECK(m[TILEX + 1].x == (unsigned short)(1 - 3));
    CHECK(m[TILEX + 1].y == 701);

    m[0].ba_sprite = 4242;
    merc_Envelope sc = merc_Envelope_init_zero;
    sc.which_body = merc_Envelope_scroll_tag;
    sc.body.scroll.direction = 1; /* left: the tiles move one place right */
    feed(sc);
    CHECK(m[1].ba_sprite == 4242);
}

namespace {

/* a message from the server through the tick's parser: its length */
int feed_message(const merc_Envelope &e)
{
    std::string m = framed(e);
    Packet p(0);
    memcpy(p.b, m.data(), m.size());
    CHECK(sv_cmd(p.b) == (int)m.size());
    return (int)m.size();
}

merc_Envelope slots_message(merc_Slots_Kind kind, unsigned index, int sprite, unsigned placement)
{
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_slots_tag;
    e.body.slots.kind = kind;
    e.body.slots.slot_count = 1;
    e.body.slots.slot[0] = {index, sprite, placement, placement};
    return e;
}

merc_Envelope stat_message(merc_Stats_Kind kind, unsigned index)
{
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_stats_tag;
    e.body.stats.kind = kind;
    e.body.stats.stat_count = 1;
    e.body.stats.stat[0].index = index;
    e.body.stats.stat[0].value_count = STAT_PARTS;
    for (int m = 0; m < STAT_PARTS; m++) {
        e.body.stats.stat[0].value[m] = 1 + m;
    }
    return e;
}

} // namespace

TEST_CASE("protocol: a slot message writes only its own slots")
{
    /* a slot number outside the array is refused, not written anywhere relative to pl */
    struct Kind {
        merc_Slots_Kind kind;
        int slots;
    };
    const Kind kinds[] = {
            {merc_Slots_Kind_BACKPACK, MAXINV}, {merc_Slots_Kind_WORN, MAXWORN}, {merc_Slots_Kind_SPELL, MAXSPELL}};
    const unsigned bad[] = {0xffffffffu, 0x80000000u, 0x7fffffffu};
    for (const Kind &k : kinds) {
        for (unsigned slot : bad) {
            memset(&client().world.pl, 0x5a, sizeof(client().world.pl));
            static unsigned char before[sizeof(client().world.pl)];
            memcpy(before, &client().world.pl, sizeof(client().world.pl));
            feed_message(slots_message(k.kind, slot, 1234, 77));
            CHECK(memcmp(before, &client().world.pl, sizeof(client().world.pl)) == 0);
        }
        /* the slot right after the last one, then the first and last ones */
        memset(&client().world.pl, 0, sizeof(client().world.pl));
        feed_message(slots_message(k.kind, (unsigned)k.slots, 1234, 77));
        static const unsigned char zero[sizeof(client().world.pl)] = {};
        CHECK(memcmp(zero, &client().world.pl, sizeof(client().world.pl)) == 0);
        for (unsigned slot : {0u, (unsigned)k.slots - 1}) {
            feed_message(slots_message(k.kind, slot, 1234, 77));
        }
        auto first = [&](int n) -> int {
            return k.kind == merc_Slots_Kind_BACKPACK ? client().world.pl.item[n]
                   : k.kind == merc_Slots_Kind_WORN   ? client().world.pl.worn[n]
                                                      : client().world.pl.spell[n];
        };
        auto second = [&](int n) -> int {
            return k.kind == merc_Slots_Kind_BACKPACK ? client().world.pl.item_p[n]
                   : k.kind == merc_Slots_Kind_WORN   ? client().world.pl.worn_p[n]
                                                      : client().world.pl.spell_end[n] - client().world.ticker;
        };
        CHECK(first(0) == 1234);
        CHECK(first(k.slots - 1) == 1234);
        CHECK(second(0) == 77);
        CHECK(second(k.slots - 1) == 77);
    }
}

TEST_CASE("protocol: an attribute or skill number at the end of its array is refused")
{
    memset(&client().world.pl, 0x5a, sizeof(client().world.pl));
    static unsigned char before[sizeof(client().world.pl)];
    memcpy(before, &client().world.pl, sizeof(before));
    feed_message(stat_message(merc_Stats_Kind_SKILL, MAXSKILL));
    feed_message(stat_message(merc_Stats_Kind_ATTRIBUTE, 5));
    feed_message(stat_message(merc_Stats_Kind_SKILL, 0xffffffffu));
    CHECK(memcmp(before, &client().world.pl, sizeof(before)) == 0);
    feed_message(stat_message(merc_Stats_Kind_SKILL, MAXSKILL - 1));
    CHECK(client().world.pl.skill[MAXSKILL - 1][ST_BARE] == 1);
    CHECK(client().world.pl.skill[MAXSKILL - 1][ST_TOTAL] == 5);
    feed_message(stat_message(merc_Stats_Kind_ATTRIBUTE, 4));
    CHECK(client().world.pl.attrib[4][ST_BARE] == 1);

    /* a value list that is not five long is left alone */
    merc_Envelope e = stat_message(merc_Stats_Kind_HP, 0);
    e.body.stats.stat[0].value_count = 4;
    memset(&client().world.pl, 0, sizeof(client().world.pl));
    feed_message(e);
    CHECK(client().world.pl.hp[ST_BARE] == 0);
    e.body.stats.stat[0].value_count = STAT_PARTS;
    feed_message(e);
    CHECK(client().world.pl.hp[ST_BARE] == 1);
}

TEST_CASE("protocol: a slot's placement and a spell's time are separate fields, the hand has its gold")
{
    memset(&client().world.pl, 0, sizeof(client().world.pl));
    merc_Envelope e = slots_message(merc_Slots_Kind_BACKPACK, 3, 100, 0);
    e.body.slots.slot[0].placement = PL_HEAD | PL_NECK;
    e.body.slots.slot[0].ticks_left = 9; /* only a spell has this */
    feed_message(e);
    CHECK(client().world.pl.item[3] == 100);
    CHECK(client().world.pl.item_p[3] == (PL_HEAD | PL_NECK));
    CHECK(client().world.pl.spell_end[3] == 0);

    e = slots_message(merc_Slots_Kind_SPELL, 2, 200, 0);
    e.body.slots.slot[0].placement = 5; /* only an item has this */
    e.body.slots.slot[0].ticks_left = 12;
    e.body.slots.slot[0].duration = 30;
    client().world.ticker = 1000;
    feed_message(e);
    CHECK(client().world.pl.spell[2] == 200);
    CHECK(client().world.pl.spell_end[2] == 1012); /* counted from the tick it arrived in */
    CHECK(client().world.pl.spell_duration[2] == 30);
    CHECK(client().world.pl.spell_perm[2] == 0);
    e.body.slots.slot[0].permanent = true;
    feed_message(e);
    CHECK(client().world.pl.spell_perm[2] == 1);
    e.body.slots.slot[0].ticks_left = 0xffffffffu; /* absurd: cut, never wrapped negative */
    feed_message(e);
    CHECK(client().world.pl.spell_end[2] > 1000);

    merc_Envelope h = merc_Envelope_init_zero;
    h.which_body = merc_Envelope_hand_tag;
    h.body.hand = {40, 0, 1500};
    feed_message(h);
    CHECK(client().world.pl.citem == 40);
    CHECK(client().world.pl.citem_p == 0);
    CHECK(client().world.pl.citem_money == 1500);
    h.body.hand = {7, PL_RING, 0};
    feed_message(h);
    CHECK(client().world.pl.citem_p == PL_RING);
    CHECK(client().world.pl.citem_money == 0);
}

TEST_CASE("protocol: a tile number at the end of the map is refused")
{
    static struct cmap tiles[TILEX * TILEY + 1];
    memset(tiles, 0, sizeof(tiles));
    client().world.map = tiles;
    const struct cmap canary = tiles[TILEX * TILEY];
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_tiles_tag;
    e.body.tiles.tile_count = 2;
    e.body.tiles.tile[0].index = TILEX * TILEY;
    e.body.tiles.tile[0].has_ba_sprite = true;
    e.body.tiles.tile[0].ba_sprite = 4321;
    e.body.tiles.tile[1].index = TILEX * TILEY - 1;
    e.body.tiles.tile[1].has_ba_sprite = true;
    e.body.tiles.tile[1].ba_sprite = 4321;
    recorded.clear();
    feed_message(e);
    CHECK(recorded == "xlog 0 corrupt tile!\n");
    CHECK(memcmp(&canary, &tiles[TILEX * TILEY], sizeof(canary)) == 0);
    CHECK(tiles[TILEX * TILEY - 1].ba_sprite == 4321);

    /* a light value keeps its 4 bits; a scroll that does not exist moves nothing */
    e.body.tiles.tile_count = 1;
    e.body.tiles.tile[0] = {};
    e.body.tiles.tile[0].index = 3;
    e.body.tiles.tile[0].has_light = true;
    e.body.tiles.tile[0].light = 0xff;
    e.body.tiles.tile[0].has_lamp = true;
    e.body.tiles.tile[0].lamp = 0xff;
    feed_message(e);
    CHECK(tiles[3].light == 15);
    CHECK(tiles[3].lamp == 15);
    tiles[0].ba_sprite = 4242;
    merc_Envelope sc = merc_Envelope_init_zero;
    sc.which_body = merc_Envelope_scroll_tag;
    sc.body.scroll.direction = 8;
    feed_message(sc);
    CHECK(tiles[1].ba_sprite == 0);
    client().world.map = nullptr;
}

TEST_CASE("protocol: the login result's tick cycle stays inside speedtab's 20 columns")
{
    /* ctick indexes speedtab[speed][ctick]; the server counts 0..19; the first tick frame steps it on */
    TempDir t;
    TestSystem sys;
    const int cases[][2] = {{0, 19}, {1, 0}, {19, 18}, {20, 19}, {255, 19}};
    for (const auto &c : cases) {
        merc_Envelope e = result(merc_LoginResult_Status_STATUS_OK);
        e.body.login_result.tick_cycle = (unsigned)c[0];
        CHECK(client().net.login_message(e) == 1);
        CHECK(client().world.ctick == c[1]);
    }
}

TEST_CASE("protocol: the name message sets the name and the race")
{
    TempDir t; /* it saves merc.toml */
    memset(client().world.pl.name, 'Z', sizeof(client().world.pl.name));
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_char_name_tag;
    memset(e.body.char_name.name, 'n', 39);
    e.body.char_name.race = 0x04030201;
    feed_message(e);
    CHECK(client().world.pl.name[0] == 'n');
    CHECK(client().world.pl.name[38] == 'n');
    CHECK(client().world.pl.name[39] == 0);
    CHECK(client().settings.okey.race == 0x04030201);
    snprintf(e.body.char_name.name, sizeof(e.body.char_name.name), "Short");
    feed_message(e);
    CHECK(std::string(client().world.pl.name) == "Short");
    CHECK(client().world.pl.name[6] == 0); /* nothing of the longer name is left */
}

TEST_CASE("protocol: a long chat line is logged as text, never as a format")
{
    /* after pieces that never end the client logs what it has; the text must never be the format
       ("%s" or "%n" in it read or wrote through whatever lay on the stack) */
    client().net = Connection{};
    recorded.clear();
    for (int n = 0; n < 5; n++) {
        merc_Envelope e = merc_Envelope_init_zero;
        e.which_body = merc_Envelope_log_tag;
        e.body.log.more = true;
        for (int k = 0; k < 101; k++) {
            e.body.log.text[k] = "%s%n"[k % 4];
        }
        feed_message(e);
    }
    REQUIRE(last_xlog_format != nullptr);
    CHECK(std::string(last_xlog_format) == "%s");
    CHECK(recorded.find("xlog 0 sv_log(): client().net.log_cnt too big!\nxlog 1 ") == 0);
}

TEST_CASE("protocol: a long chat line that never ends is logged whole, then the next line starts clean")
{
    client().net = Connection{};
    recorded.clear();
    for (int n = 0; n < 5; n++) {
        merc_Envelope e = merc_Envelope_init_zero;
        e.which_body = merc_Envelope_log_tag;
        e.body.log.more = true;
        memset(e.body.log.text, 'a', 101);
        feed_message(e);
    }
    CHECK(recorded == "xlog 0 sv_log(): client().net.log_cnt too big!\nxlog 1 " + std::string(505, 'a') + "\n");
    recorded.clear();
    merc_Envelope line = merc_Envelope_init_zero;
    line.which_body = merc_Envelope_log_tag;
    line.body.log.font = 1;
    snprintf(line.body.log.text, sizeof(line.body.log.text), "hi\n");
    feed_message(line);
    CHECK(recorded == "tlog 1 hi\n");
}

TEST_CASE("protocol: a refusal names reasons 1..12 and calls any other unknown")
{
    for (unsigned reason = 0; reason < 16; reason++) {
        merc_Envelope e = result(merc_LoginResult_Status_STATUS_REFUSED);
        e.body.login_result.exit_reason = (merc_LoginResult_ExitReason)reason;
        recorded.clear();
        feed_message(e);
        const std::string want = reason >= 1 && reason <= 12 ? std::string("xlog 1 EXIT: ") + logout_reason[reason]
                                                             : std::string("xlog 1 EXIT: Reason unknown.");
        CHECK(recorded == "xlog 1  \n" + want + "\n");
    }
}

TEST_CASE("protocol: a sound message plays its sample")
{
    TestSound sound;
    recorded.clear();
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_play_sound_tag;
    e.body.play_sound = {12, -150, 40};
    feed_message(e);
    CHECK(recorded == "sound sfx/12.wav -150 -40\n");
}

TEST_CASE("protocol: bytes that are no server message end the tick")
{
    Packet p(0);
    for (int kind : {1, 27, 52, 128, 200}) { /* codes of the old 16-byte packets */
        p.b[0] = (unsigned char)kind;
        CHECK(sv_cmd(p.b) == -1);
    }
}

TEST_CASE("protocol: every server message maps its fields to the same state (digest)")
{
    /* each kind of message is made 64 times from mostly-zero, small and a few full-range numbers, so
       slot numbers, flags and counts reach their valid branches as well as their rejected ones; the
       state every one leaves is folded (the player, the map, the looks, the connection's
       between-message state, what the stubs were asked) */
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
    auto number = [&]() -> uint32_t {
        unsigned r = next() % 100;
        return r < 40 ? 0 : r < 85 ? 1 + next() % 70 : r < 92 ? 0xffffffffu : r < 96 ? next() % 20000 : next();
    };
    Digest d;
    const pb_size_t kinds[] = {
            merc_Envelope_login_result_tag, merc_Envelope_char_name_tag,  merc_Envelope_char_mode_tag,
            merc_Envelope_stats_tag,        merc_Envelope_slots_tag,      merc_Envelope_hand_tag,
            merc_Envelope_status_tag,       merc_Envelope_play_sound_tag, merc_Envelope_tiles_tag,
            merc_Envelope_scroll_tag,       merc_Envelope_origin_tag,     merc_Envelope_look_at_tag,
            merc_Envelope_look_slots_tag,   merc_Envelope_log_tag};
    for (pb_size_t kind : kinds) {
        for (int round = 0; round < 64; round++) {
            merc_Envelope e = merc_Envelope_init_zero;
            e.which_body = kind;
            switch (kind) {
            case merc_Envelope_login_result_tag:
                e.body.login_result.status = merc_LoginResult_Status_STATUS_REFUSED;
                e.body.login_result.exit_reason = (merc_LoginResult_ExitReason)number();
                break;
            case merc_Envelope_char_name_tag:
                for (int k = 0; k < 39; k++) {
                    e.body.char_name.name[k] = next() % 5 ? (char)('a' + next() % 26) : 0;
                }
                e.body.char_name.race = number();
                break;
            case merc_Envelope_char_mode_tag:
                e.body.char_mode.mode = number();
                break;
            case merc_Envelope_stats_tag:
                e.body.stats.kind = (merc_Stats_Kind)(1 + next() % 5);
                e.body.stats.stat_count = (pb_size_t)(1 + next() % 3);
                for (unsigned k = 0; k < e.body.stats.stat_count; k++) {
                    e.body.stats.stat[k].index = number() % (MAXSKILL + 3);
                    e.body.stats.stat[k].value_count = next() % 8 == 0 ? 3 : STAT_PARTS;
                    for (unsigned m = 0; m < e.body.stats.stat[k].value_count; m++) {
                        e.body.stats.stat[k].value[m] = number();
                    }
                }
                break;
            case merc_Envelope_slots_tag:
                e.body.slots.kind = (merc_Slots_Kind)(1 + next() % 4);
                e.body.slots.slot_count = (pb_size_t)(1 + next() % 4);
                for (unsigned k = 0; k < e.body.slots.slot_count; k++) {
                    e.body.slots.slot[k] = {number() % (MAXINV + 3), (int32_t)number(), number(), number()};
                }
                break;
            case merc_Envelope_hand_tag:
                e.body.hand = {(int32_t)number(), number(), number()};
                break;
            case merc_Envelope_status_tag: {
                merc_Status &st = e.body.status;
                st.has_a_hp = next() % 2;
                st.a_hp = number();
                st.has_a_end = next() % 2;
                st.a_end = number();
                st.has_a_mana = next() % 2;
                st.a_mana = number();
                st.has_dir = next() % 2;
                st.dir = number();
                st.has_load = next() % 2;
                st.load = number();
                st.has_points = next() % 2;
                st.points = {number(), number(), number()};
                st.has_wealth = next() % 2;
                st.wealth = {number(), number(), number()};
                st.has_target = next() % 2;
                st.target.attack_cn = number();
                st.target.goto_x = number();
                st.target.goto_y = number();
                st.target.misc_action = number();
                st.target.misc_target1 = number();
                st.target.misc_target2 = number();
                break;
            }
            case merc_Envelope_play_sound_tag:
                e.body.play_sound = {(int32_t)(number() % 100), (int32_t)number() - 100, (int32_t)number() % 50};
                break;
            case merc_Envelope_tiles_tag:
                e.body.tiles.tile_count = (pb_size_t)(1 + next() % 3);
                for (unsigned k = 0; k < e.body.tiles.tile_count; k++) {
                    merc_Tile &tl = e.body.tiles.tile[k];
                    tl.index = next() % 4 ? number() % (TILEX * TILEY + 2) : number();
                    tl.has_ba_sprite = next() % 2;
                    tl.ba_sprite = number();
                    tl.has_flags = next() % 2;
                    tl.flags = number();
                    tl.has_build_flags = next() % 2;
                    tl.build_flags = (uint64_t)number() << 20 | number();
                    tl.has_lamp = next() % 2;
                    tl.lamp = number();
                    tl.has_ch_noshadow = next() % 2;
                    tl.ch_noshadow = next() % 2;
                    tl.has_injured = next() % 2;
                    tl.injured = number();
                    tl.has_tomb = next() % 2;
                    tl.tomb = number();
                    tl.has_death = next() % 2;
                    tl.death = number();
                    tl.has_emagic = next() % 2;
                    tl.emagic = number();
                    tl.has_gmagic = next() % 2;
                    tl.gmagic = number();
                    tl.has_cmagic = next() % 2;
                    tl.cmagic = number();
                    tl.has_it_sprite = next() % 2;
                    tl.it_sprite = number();
                    tl.has_it_status = next() % 2;
                    tl.it_status = number();
                    tl.has_character = next() % 2;
                    tl.character = {number(), number(), number()};
                    tl.has_who = next() % 2;
                    tl.who = {number(), number(), number()};
                    tl.has_ch_proz = next() % 2;
                    tl.ch_proz = number();
                    tl.has_light = next() % 2;
                    tl.light = number();
                    tl.has_zone = next() % 2;
                    tl.zone = number();
                    tl.has_it_alpha = next() % 2;
                    tl.it_alpha = number();
                    tl.has_it_tint = next() % 2;
                    tl.it_tint = number();
                    tl.has_ch_alpha = next() % 2;
                    tl.ch_alpha = number();
                    tl.has_ch_tint = next() % 2;
                    tl.ch_tint = number();
                }
                break;
            case merc_Envelope_scroll_tag:
                e.body.scroll.direction = number() % 10;
                break;
            case merc_Envelope_origin_tag:
                e.body.origin = {(int32_t)number(), (int32_t)number()};
                break;
            case merc_Envelope_look_at_tag: {
                merc_LookAt &l = e.body.look_at;
                l.worn_count = (pb_size_t)(next() % 15);
                for (unsigned k = 0; k < l.worn_count; k++) {
                    l.worn[k] = number();
                }
                l.sprite = number();
                l.points = number();
                l.hp = number();
                l.end = number();
                l.a_hp = number();
                l.a_end = number();
                l.cn = number();
                l.depot = next() % 2;
                l.id = number();
                l.mana = number();
                l.a_mana = number();
                l.quiet = next() % 2;
                l.extended = next() % 2;
                l.pl_price = number();
                for (int k = 0; k < 15; k++) {
                    l.name[k] = next() % 4 ? (char)('a' + next() % 26) : 0;
                }
                break;
            }
            case merc_Envelope_look_slots_tag:
                e.body.look_slots.first = number() % (MAXSHOP + 4);
                e.body.look_slots.slot_count = (pb_size_t)(1 + next() % 12);
                for (unsigned k = 0; k < e.body.look_slots.slot_count; k++) {
                    e.body.look_slots.slot[k] = {number(), number()};
                }
                break;
            case merc_Envelope_log_tag:
                e.body.log.font = number();
                e.body.log.more = next() % 3 == 0;
                for (int k = 0, n = (int)(next() % 40); k < n; k++) {
                    e.body.log.text[k] = next() % 12 ? (char)('a' + next() % 26) : '\n';
                }
                break;
            }
            unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX + 8] = {};
            size_t n = envelope_encode(e, SV_PROTO, buf, sizeof(buf));
            if (!n) {
                continue;
            }
            const int ret = sv_cmd(buf);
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
            d.value(client().net.log_cnt);
            d.bytes(client().net.log_text, sizeof(client().net.log_text));
            d.bytes(recorded.data(), recorded.size());
            recorded.clear();
        }
    }
    client().world.map = nullptr;
    char hex[32];
    snprintf(hex, sizeof(hex), "%016llx", (unsigned long long)d.h);
    CHECK(std::string(hex) == "ced8ed695275ac91");
}

TEST_CASE("protocol: a tick of more than 64 KB (the whole grid on a first update) is applied")
{
    /* many small messages, compressed as the server does it (one deflate stream, a sync flush per tick) */
    std::string payload;
    const merc_Envelope e = slots_message(merc_Slots_Kind(0), 1, 2, 3);

    while (payload.size() < 100000) {
        payload += framed(e);
    }
    REQUIRE(payload.size() < (size_t)MAX_TICK_BYTES);

    z_stream out = {};
    REQUIRE(deflateInit(&out, 9) == Z_OK);
    static unsigned char packed[MAX_TICK_BYTES];
    out.next_in = (unsigned char *)payload.data();
    out.avail_in = (uInt)payload.size();
    out.next_out = packed;
    out.avail_out = sizeof(packed);
    REQUIRE(deflate(&out, Z_SYNC_FLUSH) == Z_OK);
    const int clen = (int)(sizeof(packed) - out.avail_out);
    deflateEnd(&out);
    REQUIRE(clen + 2 < 0x8000); /* the length field has 15 bits */

    REQUIRE(inflateInit(&client().net.zs) == Z_OK);
    put_u16(client().net.tickbuf, (unsigned short)(0x8000 | (clen + 2)));
    memcpy(client().net.tickbuf + 2, packed, (size_t)clen);
    client().net.ticksize = client().net.tickstart = clen + 2;
    CHECK(client().net.apply_tick() != 0); /* and the program was not ended by a message it could not read */
    inflateEnd(&client().net.zs);
}

TEST_CASE("connection: a tick whose length has not arrived is waited for")
{
    client().net = Connection{};
    CHECK(client().net.apply_tick() == 0); /* nothing received at all */

    client().net.tickbuf[0] = 2; /* the first byte of a length of 2: the second one is still on its way */
    client().net.ticksize = 1;
    CHECK(client().net.apply_tick() == 0);
    CHECK(client().net.ticksize == 1);

    client().net.ticksize = 2; /* there it is: an empty tick */
    client().net.tickstart = 2;
    client().net.t_size = 1;
    CHECK(client().net.apply_tick() == 1);
    CHECK(client().net.ticksize == 0);
    CHECK(client().net.t_size == 0);
}

namespace {

/* a tick as the server frames it when it does not compress: its length, then its messages */
std::string plain_tick(const std::string &messages)
{
    unsigned char len[2];
    put_u16(len, (unsigned short)(messages.size() + 2));
    return std::string((const char *)len, 2) + messages;
}

} // namespace

TEST_CASE("connection: when the server closes, its last tick is applied, then the player is told once and may leave")
{
    TestSocket net;
    client().net = Connection{};
    client().logout = Logout{};
    client().world.pl.citem = 0;
    merc_Envelope hand = merc_Envelope_init_zero;
    hand.which_body = merc_Envelope_hand_tag;
    hand.body.hand.sprite = 77;
    net.inbound = plain_tick(framed(hand));
    net.closes = true;
    recorded.clear();

    client().net.receive();
    CHECK(client().logout.do_exit == 0); /* there is a tick to show first */
    CHECK(client().net.apply_tick() == 1);
    CHECK(client().world.pl.citem == 77);
    CHECK(recorded == "");

    for (int n = 0; n < 3; n++) { /* the frame loop goes on */
        client().net.receive();
        CHECK(client().net.apply_tick() == 0);
    }
    CHECK(recorded ==
          "xlog 0  \nxlog 0 The server has closed the connection. Press F12 or the Exit button to leave.\n");
    CHECK(client().logout.do_exit == 1); /* the next exit click quits */

    net.everything.clear(); /* nothing is written to a connection that is gone: the error would end the program */
    client().net.post(hand);
    CHECK(net.everything == "");
    client().logout = Logout{};
}

TEST_CASE("connection: a session the server ended with its reason gets no second message when it closes")
{
    TestSocket net;
    client().net = Connection{};
    client().logout = Logout{};
    client().logout.do_exit = 1;
    net.closes = true;
    recorded.clear();
    client().net.receive();
    client().net.apply_tick();
    CHECK(recorded == "");
    client().logout = Logout{};
}

TEST_CASE("connection: a quiet server is not a closed one")
{
    TestSocket net;
    client().net = Connection{};
    client().logout = Logout{};
    client().net.receive();
    client().net.apply_tick();
    CHECK(client().logout.do_exit == 0);
    CHECK(!client().net.closed);

    client().net.ticksize = TSIZE; /* a full buffer asks for nothing: that is no answer of the server's */
    client().net.tickstart = TSIZE;
    client().net.receive();
    CHECK(!client().net.closed);
}

TEST_CASE("connection: a login that fails closes its socket and lets Start be pressed again")
{
    TempDir t;
    TestSystem sys;
    TestSocket net;
    snprintf(app().server.host, sizeof(app().server.host), "127.0.0.1");

    client().net = Connection{};
    net.reached = false;
    Connection::connect_thread(nullptr);
    CHECK(std::string(last_status) == "STATUS: ERROR: Could not establish connection");
    CHECK(net.close_count == 1);
    CHECK(net.everything == ""); /* no Hello to nobody */
    CHECK(client().net.status == 0);

    net.reached = true; /* the server is there now but closes before it answers */
    net.closes = true;
    Connection::connect_thread(nullptr);
    CHECK(std::string(last_status) == "STATUS: ERROR: Server closed connection (2).");
    CHECK(net.close_count == 2);
    CHECK(client().net.status == 0);
}
