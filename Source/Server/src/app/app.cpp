/*
 * The application (see app.h).
 */
#include <new>

#include "app/app.h"

App the_app;

void App::reset(void)
{
    the_app.~App();
    new (&the_app) App();
}
