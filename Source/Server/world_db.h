/*
 * The whole world in world.db (Phase 5): the list of SlotTables
 * (record_db.h) that together hold everything the .dat files held, in
 * the order they are loaded and saved:
 *   globals, bans, char_templates, item_templates, map_chunks, characters,
 *   items, effects.
 * SqliteStorage and import-dat / export-dat use this list; a new kind of
 * state is one more entry (and a migration).
 */
#ifndef OPENMERC_WORLD_DB_H
#define OPENMERC_WORLD_DB_H

#include <memory>
#include <string>
#include <vector>

#include "record_db.h"

using WorldTables = std::vector<std::unique_ptr<SlotTable>>;

WorldTables world_tables(void);

/* loads every table into the world (the copies follow); a table that is
   still empty is filled from the world instead (a database made before
   that table existed). msg says what came from where. */
bool world_db_load(Db &db, WorldTables &tables, std::string &msg);

/* replaces every table with the world (import-dat), in one transaction */
bool world_db_save_all(Db &db, WorldTables &tables, std::string &msg);

#endif
