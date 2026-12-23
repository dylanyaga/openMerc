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
 * The player commands: merc-server players / player / player-set, and the same on the console. They work on the loaded world,
 * the running server's or the one the command line opened; Studio's Players workspace uses them through merc-server.
 * Each returns 0 when it is done, else 1; `msg` is what the user is told, or what was asked for.
 */
#ifndef OPENMERC_PLAYER_COMMANDS_H
#define OPENMERC_PLAYER_COMMANDS_H

#include <string>

/* one line per player whose name contains <text> (all without one): number, name, experience, 1 = online, the time of the
   last logout; with tabs between */
int players_list(const char *text, std::string &msg);

/* a player's whole record as TOML (as a character template's file); <who> is the number or the whole name */
int player_show(const char *who, std::string &msg);

/* "<number> <TOML as a quoted string>": sets those fields (Common/player_fields.h says which can be), all or none.
   What changed is logged with the values before and after. */
int player_set(const char *what, std::string &msg);

#endif
