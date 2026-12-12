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
 * merc-server: everything is in cli.cpp (cli_main), so the unit tests can
 * link all the other objects.
 */
#include <string>

#include "app/cli.h"

int main(int argc, char *argv[])
{
    return cli_main(argc, argv);
}
