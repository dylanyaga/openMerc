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
 * The global record (struct global: counters, the clock, flags) and the
 * ban list (game/session/ban_list.h) in world.db (schema version 3), as
 * EncodedTables.
 */
#ifndef OPENMERC_GLOBALS_DB_H
#define OPENMERC_GLOBALS_DB_H

#include <string>

#include "storage/db/encoded_table.h"

class BanList;
struct global;

/* the globals' fields, in table order, appended to out (see stored_bytes) */
void global_stored_bytes(const struct global &g, std::string &out);

/* game().world.globals as the one row of globals (GF_DIRTY too: set while a
   server runs, so a database left by a crash says so) */
EncodedTable globals_table();

/* the ban list (positions kept; deleted entries not stored); an empty
   table loads as 0 (no bans) */
EncodedTable bans_table(BanList &list);

#endif
