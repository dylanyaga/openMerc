/*
 * The root of the client's game-side state: there is one (client()), as the
 * server has game(). The infrastructure is App (app/app.h). So far it holds
 * the settings merc.dat keeps and the login.
 */
#ifndef OPENMERC_CLIENT_ROOT_H
#define OPENMERC_CLIENT_ROOT_H

#include "app/settings.h"
#include "app/login.h"

class Client {
  public:
    Settings settings;
    Login login;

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
