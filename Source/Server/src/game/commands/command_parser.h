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
 * The client's commands: every 16-byte packet a client sends (CL_ byte
 * first) goes to run(), which tick() calls for each packet that arrived
 * (tick_read_commands). A table maps the byte to a handler and to when it
 * runs:
 *  - any_state_stop: whatever the login state, and nothing else happens
 *    (the unique id);
 *  - any_state: whatever the login state (the login commands, the
 *    password); a playing client then goes on as for an unknown byte;
 *  - playing: only once logged in (looks, inputs, stats, the tick reply);
 *  - acting: logged in; a stunned player is told so, the command still
 *    runs (moves, item and inventory commands, F12);
 *  - not_stunned: logged in and not stunned (the shop).
 * Every command of a playing client except the automatic ones (autolook,
 * the performance report, the tick reply) counts as activity for the idle
 * timeout (Connection::lasttick2), unknown bytes too. A byte without a row
 * (or a login command from a playing client) is logged as unknown after
 * the stun check.
 *
 * One CommandParser belongs to the Game (game().client_commands); it has no
 * state. Needs net/connection.h (via core/server.h) before it in the files
 * that call it.
 */
#ifndef OPENMERC_COMMAND_PARSER_H
#define OPENMERC_COMMAND_PARSER_H

#include <stddef.h>

struct Connection;

class CommandParser {
  public:
    /* the packet in c.inbuf (was plr_cmd) */
    void run(Connection &c) const;
    /* everything that has arrived on c: the 16-byte packets and the framed
       messages, in the order they came, until a partial one is left */
    void read_input(Connection &c) const;
    /* one framed message (Common/envelope.h), its payload without the
       header: only the login's messages exist so far; bytes that are no
       message of the schema log the client out */
    void run_message(Connection &c, const unsigned char *payload, size_t len) const;
};

#endif
