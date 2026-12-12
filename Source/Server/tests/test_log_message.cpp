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
 * What a player is told in the log goes out as framed Log messages when the
 * player logged in with the framed login (a long line in pieces, each but the
 * last marked), and as 15-byte packets otherwise.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "net/connection.h"
#include "Common/envelope.h"
#include "Common/packet.h"
#include "app/game.h"

#include "characterize.h"

namespace {

/* the framed Log messages in what the connection was told, joined; the pieces' count and flags */
std::string told(Listener &ear, std::vector<bool> &more, int &font)
{
    std::string line;
    int p = 0;

    more.clear();
    while (p < ear.c.tptr) {
        REQUIRE(ear.c.tbuf[p] == SV_PROTO);
        int size = envelope_frame_size(ear.c.tbuf + p, ear.c.tptr - p);
        REQUIRE(size > 0);
        merc_Envelope e;
        REQUIRE(envelope_decode(ear.c.tbuf + p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e));
        REQUIRE(e.which_body == merc_Envelope_log_tag);
        line += e.body.log.text;
        more.push_back(e.body.log.more);
        font = (int)e.body.log.font;
        p += size;
    }
    ear.c.tptr = 0;
    return line;
}

} // namespace

TEST_CASE("log: a framed player gets the line as messages, a long one in pieces")
{
    OpenWorld w;
    const int litan = 1344;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    ear.c.proto = true;
    std::vector<bool> more;
    int font = -1;

    Character(litan).log(2, "Hello there.\n");
    CHECK(told(ear, more, font) == "Hello there.\n");
    CHECK(more == std::vector<bool>{false});
    CHECK(font == 2);

    std::string long_line(300, 'x');
    long_line += "\n";
    Character(litan).log(1, "%s", long_line.c_str());
    CHECK(told(ear, more, font) == long_line);
    CHECK(more == std::vector<bool>{true, true, false});
    CHECK(font == 1);

    ear.c.proto = false; /* the 16-byte packets as before */
    Character(litan).log(3, "Old.\n");
    CHECK(ear.c.tptr == 16);
    CHECK(ear.c.tbuf[0] == SV_LOG3);
}
