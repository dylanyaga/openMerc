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
 * The framed login (Hello, Challenge, ChallengeAnswer, LoginResult) does what
 * the 16-byte login does: each scenario runs once through the old packets and
 * once through the messages, each in a fresh world, and what the client was
 * told and where the connection ends up must be the same.
 */
#include "testutil.h"

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <string>

#include "core/server.h"
#include "net/connection.h"
#include "Common/envelope.h"
#include "Common/packet.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"
#include "game/session/login_flow.h"

namespace {

enum class Scenario {
    new_character,
    existing,
    wrong_pass,
    bad_number,
    wrong_answer,
    old_client,
    server_full,
    banned,
};

/* what the client learns, in either form */
struct Outcome {
    bool challenged = false;
    std::string motd;
    int status = 0; /* 1 ok, 2 new character, 3 queued, 4 refused */
    unsigned cn = 0, pass1 = 0, pass2 = 0, place = 0, prio = 0, reason = 0;
    LoginState state = LoginState::connect;
    unsigned long long unique = 0;
    int packets_after = 0; /* anything after the result */
};

bool fresh_login(Scenario s)
{
    return s == Scenario::new_character || s == Scenario::server_full;
}

const unsigned banned_address = 0x010010ac, home = 0x0100007f;

void read_output(Connection &c, Outcome &o)
{
    unsigned char bytes[4096];
    int n = 0;

    while (c.iptr != c.optr) {
        unsigned char *data;
        int len = c.pending(&data);
        memcpy(bytes + n, data, len);
        n += len;
        c.sent(len);
    }
    int at = 0, mod_at = 0;
    char mod[121] = {};
    while (at < n) {
        if (o.status) {
            o.packets_after++;
        }
        if (bytes[at] == SV_PROTO) {
            int size = envelope_frame_size(bytes + at, n - at);
            merc_Envelope e;
            REQUIRE(size > 0);
            REQUIRE(envelope_decode(bytes + at + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e));
            if (e.which_body == merc_Envelope_challenge_tag) {
                o.challenged = true;
                o.motd = e.body.challenge.motd;
            } else if (e.which_body == merc_Envelope_login_result_tag) {
                const merc_LoginResult &r = e.body.login_result;
                o.status = (int)r.status;
                if (r.status == merc_LoginResult_Status_STATUS_NEW_CHARACTER) {
                    o.cn = r.cn;
                    o.pass1 = r.pass1;
                    o.pass2 = r.pass2;
                }
                o.place = r.queue_place;
                o.prio = r.queue_priority;
                o.reason = r.exit_reason;
            }
            at += size;
            continue;
        }
        const unsigned char *p = bytes + at;
        switch (p[0]) {
        case SV_CHALLENGE:
            o.challenged = true;
            break;
        case SV_MOD1:
        case SV_MOD1 + 1:
        case SV_MOD1 + 2:
        case SV_MOD1 + 3:
        case SV_MOD1 + 4:
        case SV_MOD1 + 5:
        case SV_MOD1 + 6:
        case SV_MOD1 + 7:
            memcpy(mod + (p[0] - SV_MOD1) * 15, p + 1, 15);
            mod_at++;
            o.motd = mod;
            break;
        case SV_NEWPLAYER:
            o.status = 2;
            o.cn = get_u32(p + 1);
            o.pass1 = get_u32(p + 5);
            o.pass2 = get_u32(p + 9);
            break;
        case SV_LOGIN_OK:
            o.status = 1;
            break;
        case SV_CAP:
            o.status = 3;
            o.place = get_u32(p + 1);
            o.prio = get_u32(p + 5);
            break;
        case SV_EXIT:
            o.status = 4;
            o.reason = get_u32(p + 1);
            break;
        }
        at += 16;
    }
}

Outcome run(Scenario s, bool framed)
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    ensure_see_map();
    LogTo log("login.log");
    struct SimulatedClock {
        SimulatedClock()
        {
            game().clock.set_mode(Clock::Mode::simulated);
        }
        ~SimulatedClock()
        {
            game().clock.set_mode(Clock::Mode::real);
        }
    } clock;

    const int nr = MAXPLAYER - 1, dorun = 1;
    Connection &c = game().net.connection(nr);
    if (!c.tbuf) {
        c.allocate();
    }
    c.sock = 0;
    REQUIRE(c.open(open("/dev/null", O_RDWR), s == Scenario::banned ? banned_address : home));

    game().bans.add("test", "somebody", banned_address);
    if (s == Scenario::server_full) {
        game().login.set_limit(Character(), 1);
        world.globals->players_online = 1;
    }

    unsigned cn = s == Scenario::bad_number ? 0 : (fresh_login(s) ? 0 : dorun);
    unsigned pass1 = world.chars[dorun].pass1 + (s == Scenario::wrong_pass ? 1 : 0), pass2 = world.chars[dorun].pass2;
    bool fresh = fresh_login(s);
    unsigned race = 3;
    unsigned version = s == Scenario::old_client ? MINVERSION - 1 : VERSION;

    /* the first message: who is logging in */
    if (framed) {
        merc_Envelope e = merc_Envelope_init_zero;
        unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
        e.which_body = merc_Envelope_hello_tag;
        e.body.hello.protocol_version = s == Scenario::old_client ? 0 : merc_Protocol_PROTOCOL_VERSION;
        e.body.hello.client_build = version;
        e.body.hello.new_character = fresh;
        e.body.hello.race = race;
        e.body.hello.cn = cn;
        e.body.hello.pass1 = pass1;
        e.body.hello.pass2 = pass2;
        size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));
        REQUIRE(n);
        game().client_commands.run_message(c, buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER);
    } else {
        memset(c.inbuf, 0, 16);
        c.inbuf[0] = CL_CMD_UNIQUE;
        game().client_commands.run(c);
        memset(c.inbuf, 0, 16);
        c.inbuf[0] = fresh ? CL_NEWLOGIN : CL_LOGIN;
        put_u32(c.inbuf + 1, cn);
        put_u32(c.inbuf + 5, pass1);
        put_u32(c.inbuf + 9, pass2);
        game().client_commands.run(c);
    }

    /* the answer to the challenge (when there is one to answer: a wrong number ends it) */
    if (c.state == LoginState::new_challenge || c.state == LoginState::login_challenge) {
        unsigned answer = xcrypt(c.challenge) ^ (s == Scenario::wrong_answer ? 1 : 0);
        if (framed) {
            merc_Envelope e = merc_Envelope_init_zero;
            unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
            e.which_body = merc_Envelope_challenge_answer_tag;
            e.body.challenge_answer.answer = answer;
            size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));
            REQUIRE(n);
            game().client_commands.run_message(c, buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER);
        } else {
            memset(c.inbuf, 0, 16);
            c.inbuf[0] = CL_CHALLENGE;
            put_u32(c.inbuf + 1, answer);
            put_u32(c.inbuf + 5, version);
            put_u32(c.inbuf + 9, race);
            game().client_commands.run(c);
        }
    }
    game().login.step(c); /* the tick after: the character is made or logged in */

    Outcome o;
    read_output(c, o);
    o.state = c.state;
    o.unique = c.unique;
    return o;
}

} // namespace

TEST_CASE("framed login: every scenario ends as the 16-byte login does")
{
    const Scenario all[] = {Scenario::new_character, Scenario::existing,   Scenario::wrong_pass,  Scenario::bad_number,
                            Scenario::wrong_answer,  Scenario::old_client, Scenario::server_full, Scenario::banned};
    for (Scenario s : all) {
        INFO("scenario " << (int)s);
        Outcome old = run(s, false), framed = run(s, true);

        if (s != Scenario::old_client) { /* the Hello is refused before a challenge is sent */
            CHECK(framed.challenged == old.challenged);
        }
        CHECK(framed.status == old.status);
        CHECK(framed.cn == old.cn);
        CHECK(framed.pass1 == old.pass1);
        CHECK(framed.pass2 == old.pass2);
        CHECK(framed.place == old.place);
        CHECK(framed.prio == old.prio);
        CHECK(framed.reason == old.reason);
        CHECK((int)framed.state == (int)old.state);
        CHECK(framed.packets_after == old.packets_after);
        if (old.challenged) {
            CHECK(framed.motd == old.motd);
        }
        CHECK(framed.status != 0);
    }
}

TEST_CASE("framed login: the results the scenarios must reach")
{
    Outcome o = run(Scenario::new_character, true);
    CHECK(o.challenged);
    CHECK(o.status == 2);
    CHECK(o.cn > 0);
    CHECK(o.unique != 0); /* assigned, since Hello carried none */
    CHECK(o.state == LoginState::normal);

    o = run(Scenario::existing, true);
    CHECK(o.status == 1);
    CHECK(o.state == LoginState::normal);

    CHECK(run(Scenario::wrong_pass, true).reason == LO_PASSWORD);
    CHECK(run(Scenario::bad_number, true).reason == LO_CHALLENGE);
    CHECK(run(Scenario::wrong_answer, true).reason == LO_CHALLENGE);
    CHECK(run(Scenario::old_client, true).reason == LO_VERSION);
    CHECK(run(Scenario::banned, true).reason == LO_KICKED);
    o = run(Scenario::server_full, true);
    CHECK(o.status == 3);
    CHECK(o.place >= 1);
}

TEST_CASE("framed login: bytes that are no message log the client out")
{
    OpenWorld w;
    srandom(5);
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    if (!c.tbuf) {
        c.allocate();
    }
    c.sock = 0;
    REQUIRE(c.open(open("/dev/null", O_RDWR), home));

    unsigned char junk[] = {0xff, 0xff, 0xff, 0xff};
    game().client_commands.run_message(c, junk, sizeof(junk));
    Outcome o;
    read_output(c, o);
    CHECK(o.status == 4);
    CHECK(o.reason == LO_PARAMS);
    CHECK(c.state == LoginState::exit);
}

TEST_CASE("framed login: the tick reads messages that arrive in pieces, between 16-byte packets")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    ensure_see_map();
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    if (!c.tbuf) {
        c.allocate();
    }
    c.sock = 0;
    REQUIRE(c.open(open("/dev/null", O_RDWR), home));

    merc_Envelope e = merc_Envelope_init_zero;
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    e.which_body = merc_Envelope_hello_tag;
    e.body.hello.protocol_version = merc_Protocol_PROTOCOL_VERSION;
    e.body.hello.new_character = true;
    e.body.hello.race = 3;
    size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));
    REQUIRE(n > 6);

    /* the first part: nothing happens yet */
    memcpy(c.inbuf, buf, 5);
    c.in_len = 5;
    game().client_commands.read_input(c);
    CHECK(c.in_len == 5);
    CHECK(c.state == LoginState::connect);

    /* the rest, and a 16-byte packet behind it */
    memcpy(c.inbuf + 5, buf + 5, n - 5);
    memset(c.inbuf + n, 0, 16);
    c.inbuf[n] = CL_CMD_CTICK;
    c.in_len = (int)n + 16;
    game().client_commands.read_input(c);
    CHECK(c.in_len == 0);
    CHECK(c.state == LoginState::new_challenge);
    CHECK(c.proto);

    /* a length no message can have */
    c.inbuf[0] = CL_PROTO;
    put_u16(c.inbuf + 1, 60000);
    c.in_len = 3;
    game().client_commands.read_input(c);
    CHECK(c.in_len == 0);
    CHECK(c.state == LoginState::exit);
}
