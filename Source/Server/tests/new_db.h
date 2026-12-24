/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* A new, empty world.db for a test: every table there, no row. It is a copy of one that is made once by running the
   migrations; what a migration does to an old database is tested with db_migrate itself (test_db.cpp). */
#pragma once

#include "testutil.h"

#include "storage/db/db.h"

void open_new_db(Db &db, const fs::path &path);

/* one called test.db in the current directory, open */
struct TestDb {
    Db db;

    TestDb();
};
