/* the client's two roots: app() (app/app.h) and client() (app/client_root.h) */
#include <new>
#include "app/app.h"

App the_app;

void App::reset(void)
{
    the_app.~App();
    new (&the_app) App();
}
