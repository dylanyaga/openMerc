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
 * The weather zones (game/world/zones.h) in world.db (storage/db/zones_db.h):
 * a new world has the forest of content/zones, an empty table leaves the
 * zones as they are, and the snapshot writer sees a change once and gets it
 * back byte for byte.
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/zones_db.h"
#include "game/world/zones.h"
#include "app/game.h"
#include "core/server.h"

namespace {

struct TestDb {
    Db db;

    TestDb()
    {
        std::string msg;

        REQUIRE(db.open("test.db", true)); /* not the copied world.db */
        REQUIRE(db_migrate(db, msg));
    }
};

} // namespace

TEST_CASE("zones: the world made from content/ has the Strange Forest")
{
    OpenWorld w;
    const Zone *z = game().zones.find(1);

    REQUIRE(z);
    CHECK(z->name == "Strange Forest");
    CHECK(z->fog == 60);
    CHECK(game().zones.list.size() == 1);
    CHECK(game().zones.find(2) == nullptr);
    CHECK(game().zones.find(0) == nullptr);
}

TEST_CASE("zones: a database with no zone rows leaves the zones as they are")
{
    OpenWorld w;
    TestDb t;
    Zones zones;

    zones.list.push_back({5, "Kept", 10});
    CHECK(ZonesTable(zones).load_all(t.db, nullptr) == 0);
    CHECK(zones.list.size() == 1);
    CHECK(zones.find(5)->name == "Kept");
}

TEST_CASE("zones: what changes is seen once and survives world.db byte for byte")
{
    OpenWorld w;
    TestDb t;
    Zones &zones = game().zones;
    ZonesTable table(zones);
    std::vector<Change> changes;

    CHECK(table.diff(changes) == 0); /* as loaded */

    zones.list.push_back({40, "Quote \" and,\nnewline", 100});
    zones.list.push_back({65535, "Last", 0});
    REQUIRE(table.diff(changes) == 1);
    CHECK(table.diff(changes) == 0); /* taken as saved */
    {
        Transaction tx(t.db);

        REQUIRE(table.write(t.db, changes.data(), changes.data() + changes.size()));
        REQUIRE(tx.commit());
    }
    Zones back;

    REQUIRE(ZonesTable(back).load_all(t.db, nullptr) == 1);
    CHECK(back == zones);
    CHECK(back.find(40)->name == "Quote \" and,\nnewline");
    CHECK(back.find(65535)->fog == 0);

    zones.list.erase(zones.list.begin()); /* the forest goes: the rows follow */
    changes.clear();
    REQUIRE(table.diff(changes) == 1);
    {
        Transaction tx(t.db);

        REQUIRE(table.write(t.db, changes.data(), changes.data() + changes.size()));
        REQUIRE(tx.commit());
    }
    Zones after;

    REQUIRE(ZonesTable(after).load_all(t.db, nullptr) == 1);
    CHECK(after == zones);
    CHECK(after.find(1) == nullptr);
}

TEST_CASE("zones: the table refuses a zone number or a fog outside their range")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;

    CHECK_FALSE(t.db.exec("INSERT INTO zones (id, name, fog) VALUES (0, 'x', 0)"));
    CHECK_FALSE(t.db.exec("INSERT INTO zones (id, name, fog) VALUES (65536, 'x', 0)"));
    CHECK_FALSE(t.db.exec("INSERT INTO zones (id, name, fog) VALUES (1, 'x', 101)"));
    CHECK_FALSE(t.db.exec("INSERT INTO zones (id, name, fog) VALUES (1, 'x', -1)"));
    CHECK(t.db.exec("INSERT INTO zones (id, name, fog) VALUES (1, 'x', 100)"));
}
