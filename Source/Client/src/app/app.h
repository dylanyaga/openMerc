/*
 * The client's infrastructure: what the program needs whatever screen it
 * shows (the game's own state is Client, app/client_root.h). There is one
 * (app()); so far it holds the server to connect to.
 */
#ifndef OPENMERC_CLIENT_APP_H
#define OPENMERC_CLIENT_APP_H

/* the server to connect to: built in (make SERVER=host[:port], set by the
   constructor in cmdline.cpp, the one file the Makefile passes it to),
   overridden by -h/-p (parse_cmd) */
struct ServerAddress {
    char host[84];
    int port;

    ServerAddress(void);
};

class App {
  public:
    ServerAddress server;

    /* the one App (app()) replaced by a new one, as at the start of the
       process (the unit tests start a case from it) */
    static void reset(void);
};

extern App the_app;

inline App &app(void)
{
    return the_app;
}

#endif
