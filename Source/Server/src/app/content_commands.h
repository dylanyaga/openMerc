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
 * (content_commands.cpp; load-content the command: admin_commands.cpp; the files and the work: storage/content.h).
 */
#ifndef OPENMERC_CONTENT_COMMANDS_H
#define OPENMERC_CONTENT_COMMANDS_H

#include <string>

int cmd_dump_content(const char *dir);
/* the content files of dir (nullptr or "" = content/) into the world that is loaded; 0, or 1 with the world unchanged;
   msg is what to tell */
enum class WorldIs {
    running,  /* the server's own, with players in it: the NPCs that changed go and come back in ten seconds */
    stopped,  /* the same, once a server runs */
    refilled, /* all its NPCs are made anew after this */
};
int bring_in_content(const char *dir, WorldIs world, std::string &msg);
/* on the world here, which no server runs on, before its NPCs are made anew (init, reload-content) */
int load_before_populate(const char *dir);
/* the switches a new world starts with (init); content/ holds none, so whatever is not set here is off until a god turns
   it on */
void set_starting_switches(void);

#endif
