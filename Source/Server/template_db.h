/*
 * The character and item templates (tchar.dat / titem.dat) in world.db
 * (Phase 5, P5.4; schema version 4): every slot that isn't all zeros, a
 * column per field (record_fields.h). Kept as RecordTables (record_db.h),
 * so saving writes only the templates changed since the last save (god
 * commands, the web editor, respawn counters).
 */
#ifndef OPENMERC_TEMPLATE_DB_H
#define OPENMERC_TEMPLATE_DB_H

#include <cstddef>

class Db;

/* both tables from world.char_templates / world.item_templates (replacing them) */
bool templates_db_save_all(Db &db);

/* both tables into the arrays; false if there are none yet (or on error);
   rows: the number of character + item templates read */
bool templates_db_load_all(Db &db, size_t *rows);

/* the templates changed since the last save/load (inside the caller's
   transaction; then templates_db_committed / templates_db_rolled_back) */
bool templates_db_save_changed(Db &db, size_t *written);
void templates_db_committed(void);
void templates_db_rolled_back(void);

#endif
