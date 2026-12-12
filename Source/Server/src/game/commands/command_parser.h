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
 * The client's commands: every message a client sends (Common/envelope.h
 * framing) goes to run_message(), which read_input() calls for each message
 * that arrived (tick_read_commands). A table maps the message to a handler
 * and to when it runs:
 *  - playing: only once logged in (looks, say, stats, the tick reply);
 *  - acting: logged in; a stunned player is told so, the command still
 *    runs (moves, item and inventory commands, F12);
 *  - not_stunned: logged in and not stunned (the shop).
 * The login's messages (Hello, the challenge's answer) run in any state.
 * Every command of a playing client except the automatic ones (auto look,
 * the tick reply) counts as activity for the idle timeout
 * (Connection::lasttick2).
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
    /* everything that has arrived on c: the framed messages, in the order
       they came, until a partial one is left; anything else logs the client out */
    void read_input(Connection &c) const;
    /* one framed message (Common/envelope.h), its payload without the
       header: only the login's messages exist so far; bytes that are no
       message of the schema log the client out */
    void run_message(Connection &c, const unsigned char *payload, size_t len) const;
};

#endif
