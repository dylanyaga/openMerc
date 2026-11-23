/*
 * The game's network side: the listening socket, accepting clients into
 * player[] slots (Connection, connection.h), and moving bytes between the
 * sockets and the connections' buffers.
 *
 * io() is the old select() loop of game_loop, on poll(): select() cannot
 * watch descriptors numbered 1024 or higher (FD_SETSIZE), poll() has no
 * such limit. The rhythm is unchanged: game_loop calls io() on every 8th
 * tick, and io() keeps going while any socket is ready, up to 500 rounds.
 */
/* include it before server.h, or after <vector> (gendefs.h defines min/max
   macros that break the standard headers) */
#ifndef OPENMERC_NETSERVER_H
#define OPENMERC_NETSERVER_H

#include <vector>
#include <poll.h>

class Server {
  public:
    Server() = default;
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

  private:
    int sock = -1;
    std::vector<struct pollfd> fds; /* reused by io() */
    std::vector<int> slot;          /* player[] index of fds[i], 0 = the listening socket */
};

#endif
