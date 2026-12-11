/*
 * The connection to the server: its state while connecting and logging in,
 * the zlib stream of the session, the receive buffer with the ticks not yet
 * applied, and what the packet handlers keep between packets
 * (protocol.cpp). client().net.
 */
#ifndef OPENMERC_CLIENT_CONNECTION_H
#define OPENMERC_CLIENT_CONNECTION_H

#include <zlib.h>
#include "core/client.h" /* struct look */

#define TSIZE (8192 * 16) /* the receive buffer */

struct Connection {
    int status = 0;               /* so_status: 1 while connecting and logged in, 0 otherwise */
    bool net_ready = false;       /* the platform's networking is set up (once) */
    int ser_ver = 0;              /* the server's version (SV_LOGIN_OK) */
    int unique1 = 0, unique2 = 0; /* the machine ID (SV_UNIQUE, CL_CMD_UNIQUE) */
    int capcnt = 0;               /* SV_CAP answers this login */
    char mod[256] = {};           /* the message of the day, 15 bytes per SV_MOD packet */

    z_stream zs = {};                   /* the session's compressed stream */
    unsigned char tickbuf[TSIZE] = {};  /* received bytes */
    int ticksize = 0;                   /* bytes in tickbuf */
    int tickstart = 0;                  /* where the next tick starts in tickbuf */
    int t_size = 0;                     /* complete ticks in tickbuf */
    unsigned char inflated[65536] = {}; /* one tick, uncompressed */

    /* what packet handlers keep between packets */
    struct look tmplook = {}; /* SV_LOOK1..6 fill it; the last one makes it the look */
    int lastn = 0;            /* sv_setmap: the last tile changed (-1 at a new tick) */
    char log_text[512] = {};  /* sv_log: a chat line, 15 bytes per packet */
    int log_cnt = 0;
    int ignore_cnt = 0, ignore_got = 0, ignore_start = 0; /* sv_ignore's statistics */

    int opt_step = 0; /* send_opt: the next piece of the character's settings to send */
};

#endif
