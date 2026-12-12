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
 * What the network side (Server, Connection) tells its owner: a client
 * connected or is being dropped, a packet was queued, a tick's frame was
 * made, bytes went over a socket, and how long its I/O took. The net code
 * calls nothing of the game itself; the Game's implementation is
 * GameNetEvents (app/game_net.h), which logs the lines, logs a dropped
 * player out and keeps the counters. This class does nothing: a Server
 * without an owner (Server's default) uses it as it is.
 */
#ifndef OPENMERC_NET_EVENTS_H
#define OPENMERC_NET_EVENTS_H

struct Connection;

class NetEvents {
  public:
    /* the profiler's task numbers for Server::io's parts */
    static constexpr int TASK_IO = 42;   /* "net IO" */
    static constexpr int TASK_POLL = 43; /* "IDLE": waiting in poll() */

    virtual ~NetEvents() = default;

    /* the tick a new connection's idle clocks start from */
    virtual unsigned int now(void)
    {
        return 0;
    }
    /* a client was accepted into c */
    virtual void connected(Connection &)
    {}
    /* c is being dropped for `why`; its socket is closed afterwards */
    virtual void dropping(Connection &, const char *)
    {}
    /* a message (or packet) of len bytes of the given type (a message's tag) went into a tick */
    virtual void queued(unsigned char, int)
    {}
    /* c's tick became a frame: olen = its length word as sent (bit 15 =
       compressed), ilen = the tick's bytes before compression */
    virtual void framed(Connection &, int, int)
    {}
    /* bytes written to / read from a client socket */
    virtual void sent(int)
    {}
    virtual void received(int)
    {}
    /* time a part of the I/O: stop(task, start()'s value) */
    virtual unsigned long long timer_start(void)
    {
        return 0;
    }
    virtual void timer_stop(int, unsigned long long)
    {}
};

#endif
