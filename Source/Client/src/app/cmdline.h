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
 * The client's command line and the server it connects to.
 *
 * The server address is built in (make SERVER=host[:port], see the README;
 * 127.0.0.1:5555 by default) and can be overridden at start:
 *   -h <host>   server name or IPv4 address
 *   -p <port>   server port
 *   -d <dir>    folder that holds the graphics (sprites/); "-d ." for the program's own
 */
#ifndef OPENMERC_CMDLINE_H
#define OPENMERC_CMDLINE_H

#include <string>

#define CMDLINE_USAGE "Options: -h <server host>  -p <server port>  -d <graphics folder>"

/* parses the options in s (the server goes into app().server): 1 = fine, -1 = an unknown option or a missing
   value, -2 = text that is not an option */
int parse_cmd(const char *s);

/* The folder the pictures are read from: Resources/Sprites when the program runs in the source tree it was built in, so
   that a picture repainted or added there is in the game at the next start; else sprites/ beside the program, the copy
   that every package has. With -d: sprites/ in that folder and no other. */
std::string sprites_folder(void);

#endif
