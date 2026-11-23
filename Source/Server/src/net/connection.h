/*
 * One client connection: its socket, buffers, compressor and login state,
 * plus the copies of what the client was last sent (to send only changes).
 *
 * Transitional (S6b): the connections are still the global array player[]
 * indexed by an int `nr` (0 unused), and the old free functions xsend(),
 * csend(), rec_player(), send_player() remain as wrappers of the methods,
 * so their callers can move over as files are touched. S6c moves the
 * socket loop into a Server class.
 *
 * Outgoing data takes two steps: during a tick, queue() collects packets
 * in tbuf; at the end of the tick, end_tick() compresses them into one
 * frame (2-byte length, bit 15 = compressed) in the obuf ring, which
 * flush() writes to the socket as it accepts data.
 */
#ifndef OPENMERC_CONNECTION_H
#define OPENMERC_CONNECTION_H

/* needs server.h (data.h, client.h, zlib) before it */

#define MAXPLAYER 250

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
    challenge = 11,      /* (unused) */
    exit = 12,           /* logged out, closing */
};

struct Connection {
    int sock;
    unsigned int addr;
    int version;
    int race;

    unsigned char inbuf[256]; // all incoming packets have 16 bytes
    int in_len;
    unsigned char *tbuf; // this tick's packets, before compression
    unsigned char *obuf; // ring of frames waiting to be sent
    int iptr, optr, tptr;

    unsigned int challenge;
    LoginState state;
    unsigned int lasttick, lasttick2;
    unsigned int usnr;
    unsigned int pass1, pass2;
    unsigned int ltick, rtick;

    int prio;

    struct cplayer cpl;
    struct cmap cmap[TILEX * TILEY];
    struct cmap smap[TILEX * TILEY];

    // copy of map for comparision
    struct map xmap[TILEX * TILEY];

    // copy of visibility map for comparision
    int vx, vy;
    char visi[40 * 40];

    char input[128];

    // for compression
    struct z_stream_s zs;

    int ticker_started;

    unsigned long long unique;

    char passwd[16];

    int changed_field[TILEX * TILEY]; // IDs of changed fields

    /* this connection's index in player[] */
    int nr() const;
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
    /* close the connection: logs why, logs the character out */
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

extern Connection player[MAXPLAYER];

/* the old entry points (callers move to the methods as they are touched) */
void xsend(int nr, unsigned char *buf, int len);
int csend(int nr, unsigned char *buf, int len);
void send_player(int nr);
void rec_player(int nr);

#endif
