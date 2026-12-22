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
 * The login states (login_flow.h: a LoginStep per LoginState): what a
 * right answer to the challenge does in each, and what a tick does in
 * the states whose step is cheap to watch.
 */
#include "testutil.h"

#include <fcntl.h>
#include <unistd.h>

#include "Common/challenge.h"
#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "fixture.h"

namespace {

/* connection 7 on /dev/null in state s, its challenge set */
Connection &prepared(LoginState s)
{
    Connection &c = game().net.connection(7);
    if (!c.tbuf) {
        c.allocate();
    }
    if (!c.connected()) {
        REQUIRE(c.open(open("/dev/null", O_RDWR), 0x0100007f));
    }
    c.state = s;
    c.challenge = 12345;
    c.lasttick = globals()->ticker;
    c.ltick = 99;
    return c;
}

void close_it()
{
    Connection &c = game().net.connection(7);
    if (c.connected()) {
        close(c.sock);
        deflateEnd(&c.zs);
        c.sock = 0;
    }
}

} // namespace

TEST_CASE("login steps: a right answer moves on only from a challenge")
{
    BlankWorld w;
    struct {
        unsigned int state, after;
        bool unexpected;
    } rows[] = {
            {0, 0, true}, {1, 3, false}, {2, 4, false}, {3, 3, true},   {4, 4, true},    {5, 5, true},   {6, 6, true},
            {7, 7, true}, {8, 8, true},  {9, 9, true},  {10, 10, true}, {11, 10, false}, {12, 12, true}, {13, 13, true},
    };
    for (const auto &r : rows) {
        INFO("state " << r.state);
        Connection &c = prepared((LoginState)r.state);
        std::string text = logged([&] {
            merc_Envelope e = merc_Envelope_init_zero;
            e.which_body = merc_Envelope_challenge_answer_tag;
            e.body.challenge_answer.answer = xcrypt(c.challenge);
            run_envelope(c, e);
        });
        CHECK((unsigned int)c.state == r.after);
        CHECK((text.find("unexpected state") != std::string::npos) == r.unexpected);
        CHECK(text.find("Challenge ok") != std::string::npos);
        CHECK(c.ltick == (r.state == 11 ? 0u : 99u)); /* only the play step resets it */
    }
    close_it();
}

TEST_CASE("login steps: a tick waits in the queue, and logs a state that has no step")
{
    BlankWorld w;
    struct {
        unsigned int state, after;
        int waited; /* ticks since the last activity */
        bool unknown;
    } rows[] = {
            {0, 0, 0, false},
            {1, 1, 0, false},
            {2, 2, 0, false},
            {5, 5, seconds(10), false},
            {5, 3, seconds(10) + 1, false},
            {6, 6, seconds(10), false},
            {6, 4, seconds(10) + 1, false},
            {7, 7, 0, true},
            {9, 9, 0, true},
            {10, 10, 0, true},
            {11, 11, 0, true},
            {12, 12, 0, false},
            {13, 13, 0, true},
    };
    for (const auto &r : rows) {
        INFO("state " << r.state << ", waited " << r.waited);
        Connection &c = prepared((LoginState)r.state);
        c.lasttick = globals()->ticker - r.waited;
        std::string text = logged([&] { game().login.step(c); });
        CHECK((unsigned int)c.state == r.after);
        CHECK((text.find("UNKNOWN ST: " + std::to_string(r.state)) != std::string::npos) == r.unknown);
    }
    close_it();
}
