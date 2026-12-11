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
