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
 * The messages the server sends once the game runs: sv_cmd applies the next
 * one in a tick and returns its length, -1 when it is broken. The login's
 * messages are Connection::login_message's.
 */
#ifndef OPENMERC_CLIENT_SERVER_PACKETS_H
#define OPENMERC_CLIENT_SERVER_PACKETS_H

int sv_cmd(unsigned char *buf);

/* why the server refused the client or ended its session; nullptr for a number that is no reason */
const char *exit_reason(unsigned reason);

#endif
