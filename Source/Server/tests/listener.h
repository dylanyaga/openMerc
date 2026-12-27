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
 * A connection that is not one: what its character is told is collected, and
 * messages of its client can be run. Include after testutil.h.
 */
#ifndef OPENMERC_TESTS_LISTENER_H
#define OPENMERC_TESTS_LISTENER_H

#include <string>

#include "core/server.h"
#include "Common/envelope.h"
#include "app/game.h"
#include "game/commands/command_parser.h"
#include "net/connection.h"

/* a fake connection on game().net.connection(nr) that collects what its character is told */
struct Listener {
    int nr;
    Connection &c;
    bool own;
    int cn = 0;

    explicit Listener(int n) : nr(n), c(game().net.connection(n)), own(!game().net.connection(n).tbuf)
    {
        if (own) {
            c.allocate();
        }
        c.sock = 1000000; /* "connected": nothing here reads or writes it */
        c.tptr = 0;
        c.iptr = c.optr = 0;
        c.quests_shown.clear();
        c.quest_npc = 0;
        c.sprites_told.clear();
    }
    void attach(int who)
    {
        cn = who;
        c.usnr = who;
        world.chars[who].connection = nr;
    }
    /* the text he was told (each log line, padded with zeros to a multiple of 15 characters),
       then forgotten */
    std::string text()
    {
        std::string t, line;
        int p = 0;

        while (p < c.tptr) {
            int size = c.tbuf[p] == SV_PROTO ? envelope_frame_size(c.tbuf + p, c.tptr - p) : 0;
            merc_Envelope e;

            if (size <= 0) {
                break;
            }
            if (envelope_decode(c.tbuf + p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e) &&
                e.which_body == merc_Envelope_log_tag) {
                line += e.body.log.text;
                if (!e.body.log.more) {
                    line.resize((line.size() + 14) / 15 * 15, '\0');
                    t += line;
                    line.clear();
                }
            }
            p += size;
        }
        c.tptr = 0;
        c.iptr = c.optr = 0;
        return t;
    }
    ~Listener()
    {
        if (cn) {
            world.chars[cn].connection = 0;
        }
        c.usnr = 0;
        c.sock = 0;
        c.tptr = 0;
        c.iptr = c.optr = 0;
        if (own) {
            free(c.tbuf);
            free(c.obuf);
            c.tbuf = c.obuf = nullptr;
        }
    }
};

/* a message from the client, framed and handed to the parser as if it arrived */
inline void run_envelope(Connection &c, const merc_Envelope &e)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));

    REQUIRE(n);
    game().client_commands.run_message(c, buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER);
}

#endif
