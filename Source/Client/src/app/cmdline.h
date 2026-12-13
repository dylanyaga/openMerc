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
 *   -d <dir>    folder with the graphics files (gx00, pnglib)
 *   -g          draw on the GPU (the default when gfx32/ is there and the GPU starts)
 *   -s          draw in software (RGB565 in memory, the old picture)
 *   -t          the old "tricky" display flag
 */
#ifndef OPENMERC_CMDLINE_H
#define OPENMERC_CMDLINE_H

#define CMDLINE_USAGE "Options: -h <server host>  -p <server port>  -d <graphics folder>"

/* parses the options in s (the server goes into app().server): 1 = fine, -1 = an unknown option or a missing
   value, -2 = text that is not an option */
int parse_cmd(const char *s);

#endif
