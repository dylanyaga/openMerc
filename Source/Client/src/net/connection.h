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
 * The connection to the server: its state while connecting and logging in,
 * the zlib stream of the session, the receive buffer with the ticks not yet
 * applied, and what the packet handlers keep between packets
 * (server_packets.cpp). client().net.
 */
#ifndef OPENMERC_CLIENT_CONNECTION_H
#define OPENMERC_CLIENT_CONNECTION_H

#include <zlib.h>
#include "Common/sizes.h"
#include "Common/proto/gen/merc.pb.h"
#include "core/client.h" /* struct look */
#include "net/told_sprites.h"

#define TSIZE (8192 * 16) /* the receive buffer */

struct Connection {
    int status = 0;               /* so_status: 1 while connecting and logged in, 0 otherwise */
    bool net_ready = false;       /* the platform's networking is set up (once) */
    int ser_ver = 0;              /* the server's version (LoginResult) */
    int unique1 = 0, unique2 = 0; /* the machine ID (Hello, LoginResult) */
    int capcnt = 0;               /* queued answers this login */

    z_stream zs = {};                            /* the session's compressed stream */
    unsigned char tickbuf[TSIZE] = {};           /* received bytes */
    int ticksize = 0;                            /* bytes in tickbuf */
    int tickstart = 0;                           /* where the next tick starts in tickbuf */
    int t_size = 0;                              /* complete ticks in tickbuf */
    bool closed = false;                         /* the server closed the connection: nothing more comes or goes */
    unsigned char inflated[MAX_TICK_BYTES] = {}; /* one tick, uncompressed */

    ToldSprites sprites; /* what the server's numbers of sprites mean */

    /* what packet handlers keep between packets */
    struct look tmplook = {}; /* a LookAt fills it; the last of its slots makes it the look */
    char log_text[512] = {};  /* a chat line, joined from the pieces of its Log messages */
    int log_cnt = 0;

    /* the login: connect_thread (a thread of its own, started by the setup screen) runs the
       whole login: a Hello, then login_message answers each message the server sends (0 = go
       on, 1 = logged in, -1 = refused); send_message and recv_message frame one message
       (Common/envelope.h) */
    static void connect_thread(void *unused);
    int login_message(const merc_Envelope &message);
    bool send_message(const merc_Envelope &message);
    bool recv_message(merc_Envelope &message);

    /* the login has succeeded: what the server told with it becomes the game's (on the main thread; the login's only
       talks to the server and the setup screen) */
    merc_LoginResult accepted = merc_LoginResult_init_zero;
    void begin_game(void);

    /* the game: send puts one 16-byte packet on the wire; receive reads what the server has
       sent and counts the ticks complete in tickbuf; apply_tick inflates one and applies its
       packets (1 = a tick done) */
    void send_bytes(const unsigned char *buf, int total); /* all of it, waiting for room */
    void post(const merc_Envelope &message);              /* one framed message in the game */
    int receive(void);
    int apply_tick(void);

    void save_unique(void);
    void load_unique(void);

    int recv_exact(unsigned char *buf, int len); /* len bytes, however many reads they take */
    void give_up(const char *status);            /* the login failed: say why, close, Start may be pressed again */
    void session_over(void);                     /* the server closed and its last tick is applied */
    void fail(const char *err);                  /* an error the player is told, then the end */
};

#endif
