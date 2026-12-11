/*
 * The root of the client's game-side state: there is one (client()), as the
 * server has game(). The infrastructure is App (app/app.h). So far it holds
 * the settings merc.dat keeps, the login, the
 * connection, the world copy and the layout.
 */
#ifndef OPENMERC_CLIENT_ROOT_H
#define OPENMERC_CLIENT_ROOT_H

#include "app/settings.h"
#include "app/login.h"
#include "game/layout.h"
#include "game/world_copy.h"
#include "net/connection.h"

class Client {
  public:
    Settings settings;
    Login login;
    Connection net;  /* the connection to the server */
    WorldCopy world; /* what the server has told */
    Layout layout;   /* display: where the panels are */

    /* the one Client (client()) replaced by a new one, as at the start of
       the process (the unit tests start a case from it) */
    static void reset(void);
};

extern Client the_client;

inline Client &client(void)
{
    return the_client;
}

#endif
