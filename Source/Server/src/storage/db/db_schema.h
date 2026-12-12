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
 * The schema of world.db and its versions.
 *
 * The database's PRAGMA user_version is the number of migrations applied.
 * db_migrate() runs the missing ones in order, each in its own
 * transaction together with the version bump, so a database is always at
 * exactly one version. Migrations are append-only: never edit one that has
 * shipped; add the next.
 */
#ifndef OPENMERC_DB_SCHEMA_H
#define OPENMERC_DB_SCHEMA_H

#include <string>

class Db;

/* the version this build's schema is at (= the number of migrations) */
int db_schema_version(void);

/* brings <db> up to db_schema_version(); <msg> says what was done.
   Refuses (false) a database newer than this build knows. */
bool db_migrate(Db &db, std::string &msg);

/* server.conf `db_file` (default world.db, in the data directory) */
const char *db_file(void);

/* was the world in db_file() left by a server that did not shut down
   cleanly (GF_DIRTY)? 1 yes, 0 no, -1 no world (or unreadable) */
int db_world_dirty(void);

#endif
