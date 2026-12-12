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
 * The game's network side: the connections (Connection, connection.h;
 * slots 1..MAXPLAYER-1, 0 unused), the listening socket, accepting clients
 * into free slots, and moving bytes between the sockets and the
 * connections' buffers. The game's Server is game().net; serve makes it
 * listen, simulate and the tests use its connections without a socket.
 *
 * io() is the old select() loop of game_loop, on poll(): select() cannot
 * watch descriptors numbered 1024 or higher (FD_SETSIZE), poll() has no
 * such limit. The rhythm is unchanged: game_loop calls io() on every 8th
 * tick, and io() keeps going while any socket is ready, up to 500 rounds.
 */
#ifndef OPENMERC_NETSERVER_H
#define OPENMERC_NETSERVER_H

#include <vector>
#include <poll.h>

#include "net/net_events.h"

struct Connection;

class Server {
  public:
    /* the connections, zeroed (their buffers come with Connection::allocate);
       events (kept, not owned) hears what happens; none: a NetEvents that
       does nothing */
    explicit Server(NetEvents *events = nullptr);
    ~Server();
    Server(const Server &) = delete;
    Server &operator=(const Server &) = delete;

    /* open the listening TCP socket on port (0: any free one); logs and
	   returns false on failure */
    bool listen(int port);
    /* the port it listens on */
    int port(void) const;
    /* accept one waiting client into a free player[] slot (was new_player) */
    void accept_new(void);
    /* receive and send until nothing is ready (at most max_rounds rounds) */
    void io(int max_rounds = 500);
    /* close every client socket (the last step of a shutdown) */
    void close_clients(void);
    /* close the listening socket (serve's end) */
    void close_listener(void);

    /* connection nr (1..MAXPLAYER-1; defined in connection.h) */
    Connection &connection(int nr);
    const Connection &connection(int nr) const;

    /* what the connections tell their owner */
    NetEvents &events(void) const
    {
        return *events_;
    }

  private:
    Connection *conns_; /* MAXPLAYER of them */
    NetEvents *events_;
    int sock = -1;
    std::vector<struct pollfd> fds; /* reused by io() */
    std::vector<int> slot;          /* connection number of fds[i], 0 = the listening socket */
};

#endif
