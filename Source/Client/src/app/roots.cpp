/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* the client's two roots: app() (app/app.h) and client() (app/client_root.h) */
#include <new>
#include "app/app.h"
#include "app/client_root.h"

App the_app;
Client the_client;

void App::reset(void)
{
    the_app.~App();
    new (&the_app) App();
}

void Client::reset(void)
{
    the_client.~Client();
    new (&the_client) Client();
}
