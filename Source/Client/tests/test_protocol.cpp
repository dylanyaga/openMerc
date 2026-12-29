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
#include "Common/challenge.h"
#include "Common/packet.h"
#include "platform/platform.h"
#include "interface_doubles.h"
#include "known_sprites.h"
#include "temp_folder.h"
#include "platform/sound.h"
#include "net/server_packets.h"
#include "platform/system.h"
#include "app/app.h"
#include "app/client_root.h"
#include "Common/envelope.h"
#include "Common/speed_table.h"
#include "net/connection.h"

int sv_cmd(unsigned char *buf);

/* what the setup screen shows of the login */
static std::string last_motd()
{
    return app().setup_screen.motd();
}
static std::string last_status()
{
    return app().setup_screen.status();
}

/* the sounds asked for since the last call, and the lines the chat has got: "<font> <text>" each, oldest first */
static std::string sounds;
static std::string said()
{
    std::string all;

    for (int n = XLL - 1; n >= 0; n--) {
        if (client().chat.logtext[n][0]) {
            all += std::to_string((int)client().chat.logfont[n]) + " " + client().chat.logtext[n] + "\n";
        }
    }
    client().chat = Chat{};
    return all;
}

namespace {

/* one packet, the rest of a 512-byte buffer zero (sv_cmd may read a few
   bytes past a short packet, as on the real tick buffer) */
struct Packet {
    unsigned char b[512] = {}; /* room for the longest framed message (SV_PROTO) */
    explicit Packet(int kind)
    {
        b[0] = (unsigned char)kind;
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
    /* the unknown-reason text was overwritten by the reason's,
       read with any number the message held */
    const unsigned bad[] = {0, 15, 100, 0x7fffffff, 0xffffffff};
    for (unsigned reason : bad) {
        merc_Envelope e = result(merc_LoginResult_Status_STATUS_REFUSED);
        e.body.login_result.exit_reason = (merc_LoginResult_ExitReason)reason;
        app().setup_screen.set_status("");
        CHECK(client().net.login_message(e) == -1);
        CHECK(last_status() == "STATUS: Server demands exit:\nunknown reason");
    }
    merc_Envelope e = result(merc_LoginResult_Status_STATUS_REFUSED);
    e.body.login_result.exit_reason = merc_LoginResult_ExitReason_EXIT_SHUTDOWN;
    CHECK(client().net.login_message(e) == -1);
    CHECK(last_status() == "STATUS: Server demands exit:\nServer is being shutdown.");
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
    WithSocket net;
    TestSystem sys;
    CHECK(client().net.login_message(e) == 0);

    CHECK(last_motd() == std::string(120, 'a'));
    const std::vector<merc_Envelope> sent = net.messages();
    REQUIRE(sent.size() == 1);
    const merc_Envelope &answer = sent[0];
    CHECK(answer.which_body == merc_Envelope_challenge_answer_tag);
    CHECK(answer.body.challenge_answer.answer == xcrypt(0x12345678));

    /* a message of another kind is ignored */
    merc_Envelope hello = merc_Envelope_init_zero;
    hello.which_body = merc_Envelope_hello_tag;
    CHECK(client().net.login_message(hello) == 0);
}

TEST_CASE("protocol: login, a new character and an old one end the login")
{
    const TempFolder folder; /* a new character saves its keys in merc.toml */
    TestSystem sys;
    merc_Envelope e = result(merc_LoginResult_Status_STATUS_NEW_CHARACTER);
    e.body.login_result.cn = 1234;
    e.body.login_result.pass1 = 0xdeadbeef;
    e.body.login_result.pass2 = 0xcafef00d;
    e.body.login_result.server_version = 0x020e07;
    client().settings.okey = key{};
    client().world.zones.set(3, {}, true);
    CHECK(client().net.login_message(e) == 1);
    CHECK(client().settings.okey.usnr == 0); /* the login's thread leaves the game's state alone */
    client().net.begin_game();
    CHECK(client().world.zones.size() == 0); /* the server tells every zone again */
    CHECK(client().settings.okey.usnr == 1234);
    CHECK(client().settings.okey.pass1 == 0xdeadbeef);
    CHECK(client().settings.okey.pass2 == 0xcafef00d);
    CHECK(client().net.ser_ver == 0x020e07);
    CHECK(std::filesystem::exists("merc.toml"));

    merc_Envelope ok = result(merc_LoginResult_Status_STATUS_OK);
    ok.body.login_result.server_version = 0x020e08;
    CHECK(client().net.login_message(ok) == 1);
    client().net.begin_game();
    CHECK(client().net.ser_ver == 0x020e08);
    CHECK(client().settings.okey.usnr == 1234); /* an old character keeps its key */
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
    const TempFolder folder;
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
        CHECK(last_status().find(want) != std::string::npos);
    }
}

TEST_CASE("protocol: login, connect_thread sends one Hello and follows the server's messages")
{
    const TempFolder folder;
    TestSystem sys;
    WithSocket net;
    merc_Envelope challenge = merc_Envelope_init_zero;
    challenge.which_body = merc_Envelope_challenge_tag;
    challenge.body.challenge.challenge = 777;
    strcpy(challenge.body.challenge.motd, "Live long!");
    merc_Envelope ok = result(merc_LoginResult_Status_STATUS_OK);
    net.inbound = framed(challenge) + framed(ok);

    client().net = Connection{};
    client().net.closed = true; /* the last session ended */
    client().settings.okey.usnr = 4711;
    client().settings.okey.pass1 = 0xdeadbeef;
    client().settings.okey.pass2 = 0x12345678;
    client().login.race_template = 4;
    strcpy(client().login.passwd, "secret");
    snprintf(app().server.host, sizeof(app().server.host), "127.0.0.1");
    Connection::connect_thread(nullptr);

    /* a Hello, then the answer to the challenge */
    std::vector<merc_Envelope> sent = net.messages();
    REQUIRE(sent.size() == 2);
    const merc_Envelope hello = sent[0], answer = sent[1];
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

    REQUIRE(answer.which_body == merc_Envelope_challenge_answer_tag);
    CHECK(answer.body.challenge_answer.answer == xcrypt(777));
    CHECK(client().net.status == 1);
    CHECK_FALSE(client().net.closed);
    CHECK(last_motd() == "Live long!");

    /* no old character: a new one is asked for */
    client().net = Connection{};
    client().settings.okey.usnr = 0;
    net.inbound = framed(ok);
    net.inbound_at = 0;
    Connection::connect_thread(nullptr);
    sent = net.messages();
    REQUIRE(sent.size() == 1);
    REQUIRE(sent[0].which_body == merc_Envelope_hello_tag);
    CHECK(sent[0].body.hello.new_character == true);

    /* a server that closes the connection or sends something else ends the login at once */
    client().net = Connection{};
    net.inbound = "not a message at all";
    net.inbound_at = 0;
    Connection::connect_thread(nullptr);
    CHECK(client().net.status == 0);
    CHECK(last_status().find("ERROR") != std::string::npos);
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
        sounds += std::string(file) + " " + std::to_string(vol) + " " + std::to_string(pan) + "\n";
        return 0;
    }
};

} // namespace

TEST_CASE("protocol: the challenge's answer takes a character of the key for each byte of the number")
{
    REQUIRE(CHALLENGE_KEY[0] == 'I');
    REQUIRE(CHALLENGE_KEY[1] == 'f');
    CHECK((xcrypt(0) ^ 0x5a7ce52eu) == 0x49494949u); /* four times 'I' */
    CHECK((xcrypt(0x00000001) ^ 0x5a7ce52eu) == 0x49494966u);
    CHECK((xcrypt(0x01000000) ^ 0x5a7ce52eu) == 0x66494949u);
}

TEST_CASE("protocol: a framed Log message is a chat line, a long one comes in pieces")
{
    client().net = Connection{};
    said();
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
    CHECK(said() == "2 Hello there.\n"); /* the text up to the newline */
    said();
    send(std::string(120, 'a'), 1, true);
    CHECK(said() == "");
    send(std::string(30, 'b') + "\n", 1, false);
    CHECK(said() == "1 " + std::string(120, 'a') + std::string(30, 'b') + "\n");
    said();
    send("no newline", 3, false); /* the end of the message ends the line */
    CHECK(said() == "3 no newline\n");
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
    KnownSprites sprites; /* the portrait is a character's */
    sprites.add(5072, "characters/who/stand/up").read();
    same_numbers({5072, 1525, 1500, 100, 100 + MAXSHOP - 1});
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_look_at_tag;
    merc_LookAt &l = e.body.look_at;
    l.worn_count = 14;
    l.worn[2] = 1525;
    l.worn[8] = 1500;
    l.sprite = 5072;
    l.points = 77;
    l.hp = 50;
    l.end = 51;
    l.mana = 52;
    l.a_hp = 10;
    l.a_end = 11;
    l.a_mana = 12;
    l.cn = 1344;
    l.id = 28339;
    snprintf(l.name, sizeof(l.name), "Litan");
    feed(e);
    CHECK(client().world.show_look == 1);
    CHECK(client().world.look.worn[2] == 1525);
    CHECK(client().world.look.worn[8] == 1500);
    CHECK(client().world.look.sprite == 5072);
    CHECK(client().world.look.nr == 1344);
    CHECK(client().world.look.id == 28339);
    CHECK(std::string(client().world.look.name) == "Litan");
    CHECK(client().world.look.points == 77);
    CHECK(client().world.look.hp == 50);
    CHECK(client().world.look.end == 51);
    CHECK(client().world.look.mana == 52);
    CHECK(client().world.look.a_hp == 10);
    CHECK(client().world.look.a_end == 11);
    CHECK(client().world.look.a_mana == 12);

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

TEST_CASE("protocol: a tile's alpha, tint and lights are kept, what is past 255 is cut and a colour to 24 bits")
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
    e.body.tiles.tile[0].has_it_light = e.body.tiles.tile[0].has_ch_light = true;
    e.body.tiles.tile[0].it_light = 90;
    e.body.tiles.tile[0].ch_light = 100000;
    e.body.tiles.tile[0].has_it_light_colour = true;
    e.body.tiles.tile[0].it_light_colour = 0xff9cff9c;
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
    CHECK(tiles[5].it_light == 90);
    CHECK(tiles[5].ch_light == 255);
    CHECK(tiles[5].it_light_colour == 0x9cff9cu);
    CHECK(tiles[6].ch_noshadow == 0);
    CHECK(tiles[6].it_alpha == 7);
    CHECK(tiles[6].ch_tint == 0xabcdefu);
    client().world.map = nullptr;
}

TEST_CASE("protocol: a tile's scenery: the foreground, the decoration and how far it and the item are moved")
{
    client().net = Connection{};
    same_numbers({1242, 40000, 9});
    static struct cmap tiles[TILEX * TILEY];
    memset(tiles, 0, sizeof(tiles));
    client().world.map = tiles;
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_tiles_tag;
    e.body.tiles.tile_count = 2;
    merc_Tile &full = e.body.tiles.tile[0], &other = e.body.tiles.tile[1];
    full.index = 5;
    full.has_fg_sprite = full.has_decor = full.has_item_x = full.has_item_y = true;
    full.fg_sprite = 1242;
    full.decor = {40000, -16, 8};
    full.item_x = 3;
    full.item_y = -20;
    other.index = 6; /* nothing said about them: they stay */
    other.has_ba_sprite = true;
    tiles[6].fg_sprite = 9;
    tiles[6].decor_y = -7;
    std::string m = framed(e);
    Packet p(0);
    memcpy(p.b, m.data(), m.size());
    sv_cmd(p.b);
    CHECK(tiles[5].fg_sprite == 1242);
    CHECK(tiles[5].decor == 40000);
    CHECK(tiles[5].decor_x == -16);
    CHECK(tiles[5].decor_y == 8);
    CHECK(tiles[5].it_x == 3);
    CHECK(tiles[5].it_y == -20);
    CHECK(tiles[6].fg_sprite == 9);
    CHECK(tiles[6].decor_y == -7);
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
    fresh_world();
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
    KnownSprites sprites;
    sprites.add(777, "characters/who/stand/up").add(2777, "characters/other/stand/up").read();
    same_numbers({1234, 777, 2777});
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
    b.has_injured = b.has_tomb = b.has_death = b.has_spell = true;
    b.spell = 273; /* the low 8 bits */
    b.injured = 9; /* past the 4 levels */
    b.tomb = 33;   /* the low 5 bits */
    b.death = 31;
    merc_Tile &c = e.body.tiles.tile[2];
    c.index = 7;
    c.has_character = c.has_who = true;
    c.character = {2777, 4, 10}; /* the last status offset and speed there are */
    c.who = {1345, 28340, SPEEDS - 1};
    e.body.tiles.tile_count = 3;
    feed(e);
    struct cmap *m = client().world.map.data();
    CHECK(m[5].ba_sprite == 1234);
    CHECK(m[5].flags == 0x80000001u);
    CHECK(m[5].ch_sprite == 777);
    CHECK(m[5].ch_status == 3);
    CHECK(m[5].ch_stat_off == 0);
    CHECK(m[5].ch_nr == 1344);
    CHECK(m[5].ch_id == 28339);
    CHECK(m[5].ch_speed == 0);
    CHECK(m[7].ch_stat_off == 10);
    CHECK(m[7].ch_speed == SPEEDS - 1);
    CHECK(m[6].injured == 4);
    CHECK(m[6].tomb == 1);
    CHECK(m[6].death == 31);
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

    merc_Envelope sky = merc_Envelope_init_zero;
    sky.which_body = merc_Envelope_sky_tag;
    sky.body.sky = {SKY_DAY - 1, 200}; /* a tick before midnight; a moon brighter than there is one */
    feed(sky);
    CHECK(client().world.lights.time == SKY_DAY - 1);
    CHECK(client().world.lights.moon == 14);
    client().world.tick(); /* it goes on by itself */
    CHECK(client().world.lights.time == 0);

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
    e.body.slots.slot[0] = {index, (uint32_t)sprite, placement, placement};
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

TEST_CASE("protocol: the server's numbers of sprites become this client's by the names it tells")
{
    KnownSprites sprites;
    const auto name = [](unsigned number, const char *called) {
        merc_Envelope e = merc_Envelope_init_zero;
        merc_SpriteName &one = e.body.sprite_names.sprite[0];

        e.which_body = merc_Envelope_sprite_names_tag;
        e.body.sprite_names.sprite_count = 1;
        one.number = number;
        snprintf(one.name, sizeof(one.name), "%s", called);
        feed_message(e);
    };
    const auto item = [](unsigned number) {
        feed_message(slots_message(merc_Slots_Kind_BACKPACK, 0, (int)number, 0));
        return client().world.pl.item[0];
    };
    static struct cmap tiles[TILEX * TILEY];
    const auto tile = [](unsigned floor, unsigned somebody) {
        merc_Envelope e = merc_Envelope_init_zero;
        merc_Tile &t = e.body.tiles.tile[0];

        e.which_body = merc_Envelope_tiles_tag;
        e.body.tiles.tile_count = 1;
        t.has_ba_sprite = t.has_character = true;
        t.ba_sprite = floor;
        t.character.sprite = somebody;
        feed_message(e);
        return tiles[0];
    };

    client().net = Connection{};
    client().world.map = tiles;
    said();
    sprites.add(500, "things/lamp.lit.1").add(501, "things/lamp.lit.2").add(3000, "characters/who/stand/up").read();
    name(7, "things/lamp.lit.2");
    name(500, "characters/who"); /* a number of ours means nothing there */
    CHECK(item(7) == 501);
    CHECK(item(500) == 3000);
    CHECK(item(0) == 0);
    CHECK(tile(7, 500).ba_sprite == 501);
    CHECK(tiles[0].ch_sprite == 3000);
    CHECK(tile(0, 0).ch_sprite == 0);
    CHECK_FALSE(tiles[0].seen());
    CHECK(said().empty());

    /* a lamp does not walk: what comes after it is not the lamp's */
    CHECK(app().sprites.file(tile(7, 7).ch_sprite).empty());
    CHECK(app().sprites.file(tiles[0].ch_sprite + CHARACTER_PLACES - 1).empty());
    CHECK(said().empty());

    /* one this client has no picture of, and one the server has not named: nothing, but something is there */
    name(9, "things/gone");
    for (const unsigned unknown : {9u, 10u, 65535u, 4000000000u}) {
        CAPTURE(unknown);
        CHECK(item(unknown) > 0);
        CHECK(app().sprites.file(item(unknown)).empty());
        CHECK(app().sprites.file(tile(unknown, unknown).ch_sprite).empty());
        CHECK(tiles[0].seen());
    }
    CHECK(said() ==
          "1 The server shows something this client has no picture of (things/gone). A newer client will have "
          "it.\n"); /* once */

    name(7, "things/lamp.lit.1"); /* it means something else now */
    CHECK(item(7) == 500);
    name(4000000000u, "things/lamp.lit.1"); /* no number a sprite can have */
    name(0, "things/lamp.lit.1");
    CHECK(item(0) == 0);
    client().net.begin_game(); /* another server, other numbers */
    CHECK(app().sprites.file(item(7)).empty());
    client().world.map = nullptr;
}

TEST_CASE("protocol: a slot message writes only its own slots")
{
    same_numbers({1234, 65535});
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
        feed_message(slots_message(k.kind, 0, 65535, 77)); /* the highest number a sprite can have */
        CHECK(first(0) == 65535);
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

TEST_CASE("protocol: attributes and skills are cut to a byte, the pools to 16 bits")
{
    memset(&client().world.pl, 0, sizeof(client().world.pl));
    for (merc_Stats_Kind kind : {merc_Stats_Kind_ATTRIBUTE, merc_Stats_Kind_SKILL, merc_Stats_Kind_HP}) {
        merc_Envelope e = stat_message(kind, 0);
        e.body.stats.stat[0].value[ST_BARE] = 0x12345;
        feed_message(e);
    }
    CHECK(client().world.pl.attrib[0][ST_BARE] == 0x45);
    CHECK(client().world.pl.skill[0][ST_BARE] == 0x45);
    CHECK(client().world.pl.hp[ST_BARE] == 0x2345);
}

TEST_CASE("protocol: a slot's placement and a spell's time are separate fields, the hand has its gold")
{
    memset(&client().world.pl, 0, sizeof(client().world.pl));
    same_numbers({100, 200, 40});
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
    same_numbers({4321});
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
    said();
    feed_message(e);
    CHECK(said() == "0 corrupt tile!\n");
    CHECK(memcmp(&canary, &tiles[TILEX * TILEY], sizeof(canary)) == 0);
    CHECK(tiles[TILEX * TILEY - 1].ba_sprite == 4321);

    /* a light value keeps its 4 bits; a run past the last tile, whatever its numbers, changes nothing */
    auto light = [&](std::initializer_list<unsigned> run) {
        merc_Envelope l = merc_Envelope_init_zero;

        l.which_body = merc_Envelope_tile_lights_tag;
        for (unsigned v : run) {
            l.body.tile_lights.run[l.body.tile_lights.run_count++] = v;
        }
        feed_message(l);
    };
    light({3, 2, 0xffffff4fu});
    CHECK(tiles[2].light == 0);
    for (int n : {3, 4}) {
        CHECK(tiles[n].light == 15);
        CHECK(tiles[n].lamp == 4);
    }
    CHECK(tiles[5].light == 0);
    said();
    for (auto run : {std::initializer_list<unsigned>{TILEX * TILEY, 1, 7},
                     {TILEX * TILEY - 1, 2, 7},
                     {1, 0xffffffffu, 7},
                     {0xffffffffu, 2, 7}}) {
        light(run);
        CHECK(said() == "0 corrupt light!\n");
    }
    CHECK(memcmp(&canary, &tiles[TILEX * TILEY], sizeof(canary)) == 0);
    light({0, TILEX * TILEY, 7});
    CHECK(tiles[0].light == 7);
    CHECK(tiles[TILEX * TILEY - 1].light == 7);
    light({0, 1}); /* half a run is none */
    CHECK(tiles[0].light == 7);

    /* a scroll that does not exist moves nothing */
    tiles[0].ba_sprite = 4242;
    merc_Envelope sc = merc_Envelope_init_zero;
    sc.which_body = merc_Envelope_scroll_tag;
    sc.body.scroll.direction = 8;
    feed_message(sc);
    CHECK(tiles[1].ba_sprite == 0);
    client().world.map = nullptr;
}

TEST_CASE("protocol: the login result's tick cycle stays inside the speed table's 20 ticks")
{
    /* ctick is the speed table's tick; the server counts 0..19; the first tick frame steps it on */
    const TempFolder folder;
    TestSystem sys;
    const int cases[][2] = {{0, 19}, {1, 0}, {19, 18}, {20, 19}, {255, 19}};
    for (const auto &c : cases) {
        merc_Envelope e = result(merc_LoginResult_Status_STATUS_OK);
        e.body.login_result.tick_cycle = (unsigned)c[0];
        CHECK(client().net.login_message(e) == 1);
        client().net.begin_game();
        CHECK(client().world.ctick == c[1]);
    }
}

TEST_CASE("protocol: the name message sets the name and the race")
{
    const TempFolder folder; /* it saves merc.toml */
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
    CHECK(std::filesystem::exists("merc.toml")); /* kept for the next start */
    snprintf(e.body.char_name.name, sizeof(e.body.char_name.name), "Short");
    feed_message(e);
    CHECK(std::string(client().world.pl.name) == "Short");
    CHECK(client().world.pl.name[6] == 0); /* nothing of the longer name is left */
    CHECK(std::string(client().settings.okey.name) == "Short");
    CHECK(client().settings.okey.name[6] == 0);
}

TEST_CASE("protocol: a long chat line is logged as text, never as a format")
{
    /* after pieces that never end the client logs what it has; the text must never be the format
       ("%s" or "%n" in it read or wrote through whatever lay on the stack) */
    client().net = Connection{};
    said();
    for (int n = 0; n < 5; n++) {
        merc_Envelope e = merc_Envelope_init_zero;
        e.which_body = merc_Envelope_log_tag;
        e.body.log.more = true;
        for (int k = 0; k < 101; k++) {
            e.body.log.text[k] = "%s%n"[k % 4];
        }
        feed_message(e);
    }
    const std::string got = said(), whole = "%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%s%n%"
                                            "s%n%s%n%s%n%s%n%s%n%s%n%s%n%";
    CHECK(got == "0 The server sent a line without an end:\n1 " + whole + whole + whole + whole + whole + "\n");
}

TEST_CASE("protocol: a long chat line that never ends is logged whole, then the next line starts clean")
{
    client().net = Connection{};
    said();
    for (int n = 0; n < 5; n++) {
        merc_Envelope e = merc_Envelope_init_zero;
        e.which_body = merc_Envelope_log_tag;
        e.body.log.more = true;
        memset(e.body.log.text, 'a', 101);
        feed_message(e);
    }
    CHECK(said() == "0 The server sent a line without an end:\n1 " + std::string(505, 'a') + "\n");
    said();
    merc_Envelope line = merc_Envelope_init_zero;
    line.which_body = merc_Envelope_log_tag;
    line.body.log.font = 1;
    snprintf(line.body.log.text, sizeof(line.body.log.text), "hi\n");
    feed_message(line);
    CHECK(said() == "1 hi\n");
}

TEST_CASE("protocol: the end of the session names its reason, and calls a number that is none unknown")
{
    auto ended_for = [](unsigned reason) {
        merc_Envelope e = result(merc_LoginResult_Status_STATUS_REFUSED);

        e.body.login_result.exit_reason = (merc_LoginResult_ExitReason)reason;
        said();
        client().logout = Logout{};
        feed_message(e);
        CHECK(client().logout.do_exit == 1);
        return said();
    };

    CHECK(ended_for(merc_LoginResult_ExitReason_EXIT_CHALLENGE) == "1  \n1 EXIT: Client failed challenge.\n");
    CHECK(ended_for(merc_LoginResult_ExitReason_EXIT_TAVERN) == "1  \n1 EXIT: You entered a Tavern.\n");
    CHECK(ended_for(merc_LoginResult_ExitReason_EXIT_KICKED).find("banned for an hour") != std::string::npos);
    for (unsigned reason : {0u, 15u, 0xffffffffu}) {
        CHECK(ended_for(reason) == "1  \n1 EXIT: Reason unknown.\n");
    }
    client().logout = Logout{};
}

TEST_CASE("protocol: a login result that is no refusal ends nothing while playing")
{
    client().logout = Logout{};
    said();
    feed_message(result(merc_LoginResult_Status_STATUS_OK));
    CHECK(client().logout.do_exit == 0);
    CHECK(said() == "");
}

TEST_CASE("protocol: hitpoints, endurance, mana, attributes and skills go to their own places")
{
    auto &pl = client().world.pl;
    struct {
        merc_Stats_Kind kind;
        const int *parts;
    } const places[] = {{merc_Stats_Kind_HP, pl.hp},
                        {merc_Stats_Kind_ENDURANCE, pl.end},
                        {merc_Stats_Kind_MANA, pl.mana},
                        {merc_Stats_Kind_ATTRIBUTE, pl.attrib[2]},
                        {merc_Stats_Kind_SKILL, pl.skill[2]}};

    for (const auto &place : places) {
        pl = cplayer{};
        feed_message(stat_message(place.kind, 2));
        for (const auto &p : places) {
            CHECK(p.parts[ST_BARE] == (&p == &place ? 1 : 0));
            CHECK(p.parts[ST_TOTAL] == (&p == &place ? STAT_PARTS : 0));
        }
    }
}

TEST_CASE("protocol: a status message changes only what it carries")
{
    auto &pl = client().world.pl;
    merc_Envelope e = merc_Envelope_init_zero;
    merc_Status &st = e.body.status;

    pl = cplayer{};
    pl.a_end = 11;
    pl.gold = 12;
    pl.walking = true;
    pl.goto_x = 13;
    client().world.load = 14;
    e.which_body = merc_Envelope_status_tag;
    st.has_a_hp = st.has_a_mana = st.has_dir = st.has_points = true;
    st.a_hp = 21;
    st.a_mana = 22;
    st.dir = DX_LEFTUP;
    st.points = {23, 24, 25};
    feed_message(e);
    CHECK(pl.a_hp == 21);
    CHECK(pl.a_mana == 22);
    CHECK(pl.dir == DX_LEFTUP);
    CHECK(pl.points == 23);
    CHECK(pl.points_tot == 24);
    CHECK(pl.kindred == 25);
    CHECK(pl.a_end == 11);
    CHECK(pl.gold == 12);
    CHECK(pl.walking);
    CHECK(pl.goto_x == 13);
    CHECK(client().world.load == 14);

    st = merc_Status merc_Status_init_zero;
    st.has_a_end = st.has_load = st.has_wealth = st.has_target = true;
    st.a_end = 31;
    st.load = 32;
    st.wealth = {33, 34, 35};
    st.target.attack_cn = 36;
    st.target.has_walk = true;
    st.target.walk = {37, 38};
    st.target.misc_action = DR_GIVE;
    st.target.misc_target1 = 39;
    st.target.misc_target2 = 40;
    feed_message(e);
    CHECK(pl.a_end == 31);
    CHECK(client().world.load == 32);
    CHECK(pl.gold == 33);
    CHECK(pl.armor == 34);
    CHECK(pl.weapon == 35);
    CHECK(pl.attack_cn == 36);
    CHECK(pl.walking);
    CHECK(pl.goto_x == 37);
    CHECK(pl.goto_y == 38);
    CHECK(pl.misc_action == DR_GIVE);
    CHECK(pl.misc_target1 == 39);
    CHECK(pl.misc_target2 == 40);
    CHECK(pl.a_hp == 21);
    CHECK(pl.points == 23);

    st.target.has_walk = false; /* the walk is over, the rest goes on */
    feed_message(e);
    CHECK_FALSE(pl.walking);
    CHECK(pl.attack_cn == 36);
}

TEST_CASE("protocol: the speed mode is kept; an item on a tile has its own fields; a scroll past the eight is none")
{
    static struct cmap tiles[TILEX * TILEY];
    merc_Envelope e = merc_Envelope_init_zero;

    memset(tiles, 0, sizeof(tiles));
    client().world.map = tiles;
    e.which_body = merc_Envelope_char_mode_tag;
    e.body.char_mode.mode = 2;
    feed_message(e);
    CHECK(client().world.pl.mode == 2);

    e = merc_Envelope merc_Envelope_init_zero;
    e.which_body = merc_Envelope_tiles_tag;
    e.body.tiles.tile_count = 1;
    e.body.tiles.tile[0].index = 3;
    e.body.tiles.tile[0].has_it_sprite = e.body.tiles.tile[0].has_it_status = e.body.tiles.tile[0].has_ch_proz = true;
    e.body.tiles.tile[0].it_sprite = 20001;
    same_numbers({20001});
    e.body.tiles.tile[0].it_status = 6;
    e.body.tiles.tile[0].ch_proz = 55;
    feed_message(e);
    CHECK(tiles[3].it_sprite == 20001);
    CHECK(tiles[3].it_status == 6);
    CHECK(tiles[3].ch_proz == 55);
    CHECK(tiles[3].ch_sprite == 0);

    e = merc_Envelope merc_Envelope_init_zero;
    e.which_body = merc_Envelope_scroll_tag;
    e.body.scroll.direction = 8;
    feed_message(e);
    CHECK(tiles[3].it_sprite == 20001);
    client().world.map = nullptr;
}

TEST_CASE("protocol: a plain look gives the character's name away, a quiet one shows no window")
{
    merc_Envelope e = merc_Envelope_init_zero;

    client().world.names = KnownNames{};
    client().world.show_look = 0;
    e.which_body = merc_Envelope_look_at_tag;
    e.body.look_at.cn = 1344;
    e.body.look_at.id = 9;
    e.body.look_at.quiet = true;
    snprintf(e.body.look_at.name, sizeof(e.body.look_at.name), "Litan");
    feed_message(e);
    CHECK(client().world.show_look == 0);
    CHECK(client().world.names.of(1344) == "Litan");
    e.body.look_at.quiet = false;
    feed_message(e);
    CHECK(client().world.show_look == 1);
    CHECK(client().screen.look_timer == 10 * TICKS);
}

TEST_CASE("protocol: a message cut short is refused")
{
    merc_Envelope e = merc_Envelope_init_zero;
    Packet p(0);

    e.which_body = merc_Envelope_char_name_tag;
    snprintf(e.body.char_name.name, sizeof(e.body.char_name.name), "Somebody");
    const std::string m = framed(e);
    memcpy(p.b, m.data(), m.size());
    REQUIRE(sv_cmd(p.b) == (int)m.size());
    p.b[1] = p.b[2] = 0xff; /* a length no message has */
    CHECK(sv_cmd(p.b) == -1);
}

TEST_CASE("protocol: a sound message plays its sample")
{
    TestSound sound;
    sounds.clear();
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_play_sound_tag;
    e.body.play_sound = {12, -150, 40};
    feed_message(e);
    CHECK(sounds == "sfx/12.wav -150 -40\n");
}

TEST_CASE("protocol: bytes that are no server message end the tick")
{
    Packet p(0);
    for (int kind : {1, 27, 52, 128, 200}) { /* codes of the old 16-byte packets */
        p.b[0] = (unsigned char)kind;
        CHECK(sv_cmd(p.b) == -1);
    }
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
    WithSocket net;
    client().net = Connection{};
    same_numbers({77});
    client().logout = Logout{};
    client().world.pl.citem = 0;
    merc_Envelope hand = merc_Envelope_init_zero;
    hand.which_body = merc_Envelope_hand_tag;
    hand.body.hand.sprite = 77;
    net.inbound = plain_tick(framed(hand));
    net.closes = true;
    said();

    client().net.receive();
    CHECK(client().logout.do_exit == 0); /* there is a tick to show first */
    CHECK(client().net.apply_tick() == 1);
    CHECK(client().world.pl.citem == 77);
    CHECK(said() == "");

    for (int n = 0; n < 3; n++) { /* the frame loop goes on */
        client().net.receive();
        CHECK(client().net.apply_tick() == 0);
    }
    CHECK(said() == "0  \n0 The server has closed the connection. Press F12 or the Exit button to leave.\n");
    CHECK(client().logout.do_exit == 1); /* the next exit click quits */

    CHECK(net.sent() == ""); /* nothing is written to a connection that is gone: the error would end the program */
    client().net.post(hand);
    CHECK(net.sent() == "");
    client().logout = Logout{};
}

TEST_CASE("connection: ticks that come together are applied one at a time, in order")
{
    WithSocket net;
    client().net = Connection{};
    same_numbers({77, 78, 79});
    client().logout = Logout{};
    merc_Envelope hand = merc_Envelope_init_zero;
    hand.which_body = merc_Envelope_hand_tag;
    for (int sprite : {77, 78, 79}) {
        hand.body.hand.sprite = sprite;
        net.inbound += plain_tick(framed(hand));
    }
    client().net.receive();
    CHECK(client().net.t_size == 3);
    unsigned ticks = (unsigned)client().world.ticker;

    for (int sprite : {77, 78, 79}) {
        CHECK(client().net.apply_tick() == 1);
        CHECK(client().world.pl.citem == sprite);
        CHECK((unsigned)client().world.ticker == ++ticks); /* and the world here goes on by one */
    }
    CHECK(client().net.apply_tick() == 0);
}

TEST_CASE("connection: a session the server ended with its reason gets no second message when it closes")
{
    WithSocket net;
    client().net = Connection{};
    client().logout = Logout{};
    client().logout.do_exit = 1;
    net.closes = true;
    said();
    client().net.receive();
    client().net.apply_tick();
    CHECK(said() == "");
    client().logout = Logout{};
}

TEST_CASE("connection: a quiet server is not a closed one")
{
    WithSocket net;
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
    const TempFolder folder;
    TestSystem sys;
    WithSocket net;
    snprintf(app().server.host, sizeof(app().server.host), "127.0.0.1");

    client().net = Connection{};
    net.reached = false;
    Connection::connect_thread(nullptr);
    CHECK(last_status() == "STATUS: ERROR: Could not establish connection");
    CHECK(net.close_count == 1);
    CHECK(net.sent() == ""); /* no Hello to nobody */
    CHECK(client().net.status == 0);

    net.reached = true; /* the server is there now but closes before it answers */
    net.closes = true;
    Connection::connect_thread(nullptr);
    CHECK(last_status() == "STATUS: ERROR: Server closed connection (2).");
    CHECK(net.close_count == 2);
    CHECK(client().net.status == 0);
}
