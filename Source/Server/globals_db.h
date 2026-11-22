/*
 * The global record (struct global: counters, the clock, flags) and the
 * ban list (bans.h) in world.db (Phase 5, P5.3; schema version 3).
 * Callers handle transactions; errors are logged.
 */
#ifndef OPENMERC_GLOBALS_DB_H
#define OPENMERC_GLOBALS_DB_H

class Db;

/* world.globals into the globals row */
bool globals_db_save(Db &db);

/* the globals row into world.globals, keeping the live GF_DIRTY bit (it
   belongs to the files being open, not to the saved state); false if
   there is no row yet (or on error) */
bool globals_db_load(Db &db);

/* the ban list into the bans table (replacing it), and back */
bool bans_db_save(Db &db);
bool bans_db_load(Db &db);

#endif
