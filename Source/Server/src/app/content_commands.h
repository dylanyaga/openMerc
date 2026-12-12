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
 * merc-server dump-content [dir] / load-content [dir]
 * (content_commands.cpp; the files and the work: storage/content.h).
 */
#ifndef OPENMERC_CONTENT_COMMANDS_H
#define OPENMERC_CONTENT_COMMANDS_H

int cmd_dump_content(const char *dir);
int cmd_load_content(const char *dir);

#endif
