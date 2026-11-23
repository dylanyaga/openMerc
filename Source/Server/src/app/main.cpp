/*
 * merc-server: everything is in cli.cpp (cli_main), so the unit tests can
 * link all the other objects.
 */
#include <string>

#include "app/cli.h"

int main(int argc, char *argv[])
{
    return cli_main(argc, argv);
}
