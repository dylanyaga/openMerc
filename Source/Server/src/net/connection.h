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
 * One client connection: its socket, buffers, compressor and login state,
 * plus the copies of what the client was last sent (to send only changes).
 *
 * The connections belong to the Server (netserver.h; the game's is
 * game().net), numbered 1..MAXPLAYER-1 (0 unused): server.connection(nr).
 * What happens on the way (drops, counted bytes) goes to the Server's
 * NetEvents (net_events.h); the old free functions xsend() and csend()
 * for the game's connections are in app/game_net.h.
 *
 * Outgoing data takes two steps: during a tick, queue() collects packets
 * in tbuf; at the end of the tick, end_tick() compresses them into one
 * frame (2-byte length, bit 15 = compressed) in the obuf ring, which
 * flush() writes to the socket as it accepts data.
 */
#ifndef OPENMERC_CONNECTION_H
#define OPENMERC_CONNECTION_H

/* needs server.h (data.h, client.h, zlib) before it */

#include <bitset>
#include "net/netserver.h"
#include "Common/envelope.h"
#include "game/world/visibility.h"
#include "game/quests/quest_shown.h"

#define MAXPLAYER 250

/* what a connection keeps of the client's input: one framed message (the 16-byte old commands fit too) */
constexpr int INBUFSIZE = (int)(ENVELOPE_HEADER + ENVELOPE_MAX);

/* where a connection is in the login sequence (the values are the old
   ST_* numbers, which only the server uses) */
enum class LoginState : unsigned int {
    connect = 0,         /* connected, nothing received yet */
    new_challenge = 1,   /* a new character was asked for: challenge sent */
    login_challenge = 2, /* a login was asked for: challenge sent */
    newlogin = 3,        /* challenge answered: create the character */
    login = 4,           /* challenge answered: log the character in */
    newcap = 5,          /* server full: waiting to create */
    cap = 6,             /* server full: waiting to log in */
    normal = 10,         /* playing */
    exit = 12,           /* logged out, closing */
};

struct Connection {
    int sock;
    unsigned int addr;
    int version;
    int race;

    unsigned char inbuf[INBUFSIZE]; // the framed messages that have arrived (Common/envelope.h)
    int in_len;
    unsigned char *tbuf; // this tick's packets, before compression
    unsigned char *obuf; // ring of frames waiting to be sent
    int iptr, optr, tptr;

    unsigned int challenge;
    LoginState state;
    unsigned int lasttick, lasttick2;
    int describe_from = 0;  /* the tick the current second of Describe commands began */
    int describe_count = 0; /* how many it has had since */
    unsigned int usnr;
    unsigned int pass1, pass2;
    unsigned int ltick, rtick;

    int prio;

    struct cplayer cpl;
    struct cmap cmap[TILEX * TILEY];
    struct cmap smap[TILEX * TILEY];
    std::bitset<TILEX * TILEY> made; // the tiles of smap that were made again since the client was last told

    // copy of map for comparision
    struct map xmap[TILEX * TILEY];

    // copy of visibility map for comparision
    int vx, vy;
    char visi[Visibility::SIZE * Visibility::SIZE];
    int seen_by = -1;      // the daylight and the character's eyes the view was made for (ViewArea::update)
    Visibility::Wide wide; // the same out to the window's edge, for what the view shows (view_sync.cpp)

    char input[128];

    // for compression
    struct z_stream_s zs;

    int ticker_started;
    bool zones_sent;        // the zones' weather has gone to this client
    unsigned zones_version; // the wetness version it was told
    int sky_sent;           // the hour and the moon this client knows of (hour * 16 + moon), -1 = none
    bool wind_sent;         // the wind has gone to this client
    unsigned wind_version;  // the wind version it was told

    std::vector<bool> sprites_told; // by number: the client knows its name (app/game_net.h)

    std::vector<QuestShown> quests_shown; // the quest log as the client has it
    int quest_npc = 0;                    // the NPC his quest window is open at (0 = none that we know of)

    unsigned long long unique;

    char passwd[16];

    /* this connection's number in its Server and the Server (set when the
	   Server is made) */
    int slot_nr;
    Server *server;
    int nr() const
    {
        return slot_nr;
    }
    bool connected() const
    {
        return sock != 0;
    }

    /* allocate the buffers (once, at start-up) */
    void allocate(void);
    /* take over a connected socket (or, simulated, any descriptor):
	   reset everything and start the compressor; false if that fails
	   (the descriptor is then closed) */
    bool open(int fd, unsigned int address);
    /* close the connection; the Server's events hear why first (the
	   game logs it and logs the character out) */
    void drop(const char *why);

    /* add a packet to this tick's data (xsend) */
    void queue(const unsigned char *buf, int len);
    /* add bytes to the outgoing ring as they are (csend); -1 if the ring is
	   full, which drops the connection */
    int send_raw(const unsigned char *buf, int len);
    /* end of tick: this tick's packets as one frame into the ring */
    void end_tick(unsigned char *scratch, int scratchsize);
    /* the next contiguous part of the ring waiting to be sent */
    int pending(unsigned char **data) const;
    /* that many bytes were sent */
    void sent(int len);
    /* write what the socket takes now (send_player) */
    void flush(void);
    /* read what the socket has now (rec_player) */
    void receive(void);
};

inline Connection &Server::connection(int nr)
{
    return conns_[nr];
}
inline const Connection &Server::connection(int nr) const
{
    return conns_[nr];
}

#endif
