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
 * The whole world in world.db: the list of SlotTables
 * (record_db.h) that together hold everything the .dat files held, in
 * the order they are loaded and saved:
 *   globals, bans, char_templates, item_templates, map_chunks, characters,
 *   items, effects, recipes.
 * SqliteStorage and import-dat use this list; a new kind of
 * state is one more entry (and a migration).
 */
#ifndef OPENMERC_WORLD_DB_H
#define OPENMERC_WORLD_DB_H

#include <memory>
#include <string>
#include <vector>

#include "storage/db/record_db.h"

using WorldTables = std::vector<std::unique_ptr<SlotTable>>;

WorldTables world_tables(void);

/* loads every table into the world (the copies follow); a table that is
   still empty is stored from the world instead (an empty World: nothing,
   the globals zero). msg says what came from where. */
bool world_db_load(Db &db, WorldTables &tables, std::string &msg);

/* replaces every table with the world (import-dat), in one transaction */
bool world_db_save_all(Db &db, WorldTables &tables, std::string &msg);

#endif
