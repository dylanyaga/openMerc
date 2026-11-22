/*
 * The map (map.dat: MAPX x MAPY tiles of struct map) in world.db (Phase 5,
 * P5.5; schema version 5): table map_chunks, one row per 32x32 chunk that
 * isn't all zeros, a BLOB column per field. Saving writes only the chunks
 * changed since the last save or load (the copy follows after
 * map_db_committed; map_db_rolled_back keeps them for the next save).
 */
#ifndef OPENMERC_MAP_DB_H
#define OPENMERC_MAP_DB_H

#include <cstddef>

class Db;

#define MAP_CHUNK 32

/* the whole map into the table (replacing it) */
bool map_db_save_all(Db &db);

/* the table into world.map (missing chunks become zeros); false if the
   table is empty (or on error); chunks = rows read */
bool map_db_load_all(Db &db, size_t *chunks);

/* the chunks changed since the last save/load */
bool map_db_save_changed(Db &db, size_t *written);
void map_db_committed(void);
void map_db_rolled_back(void);

#endif
