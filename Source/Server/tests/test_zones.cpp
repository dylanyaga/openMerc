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

#include <set>
#include <string>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/zones_db.h"
#include "game/world/zones.h"
#include "game/world/calendar.h"
#include "app/game.h"
#include "core/server.h"

namespace {

struct TestDb {
    Db db;

    TestDb()
    {
        std::string msg;

        REQUIRE(db.open("test.db", true));
        REQUIRE(db_migrate(db, msg));
    }
};

} // namespace

TEST_SUITE_BEGIN("content");

TEST_CASE("zones: the zones of content/ are well formed, and every painted tile has its zone")
{
    OpenWorld w;
    std::set<int> ids;

    CHECK(game().zones.list.size() > 0);
    CHECK(game().zones.find(0) == nullptr);
    for (const Zone &z : game().zones.list) {
        INFO("zone ", z.id, " ", z.name);
        CHECK(z.id >= 1);
        CHECK(z.id <= 65535);
        CHECK(ids.insert(z.id).second); /* once */
        CHECK_FALSE(z.name.empty());
        CHECK(game().zones.find(z.id) == &z);
        std::set<int> kinds;
        for (const ZoneEffect &e : z.effects) {
            const bool content_kind = e.kind > 0 && e.kind < ZE_KINDS && e.kind != ZE_WET && e.kind != ZE_SNOWCOVER;

            CHECK(content_kind); /* wet and snow cover are states the server works out */
            CHECK(e.strength >= 0);
            CHECK(e.strength <= 100);
            CHECK(kinds.insert(e.kind).second);
            CHECK(z.effect(e.kind) != nullptr);
        }
    }
    bool unknown = false;
    for (size_t m = 0; m < (size_t)MAPX * MAPY; m++) {
        const unsigned z = world.map[m].zone;

        unknown = unknown || (z != 0 && !game().zones.find((int)z));
    }
    CHECK_FALSE(unknown);
}

TEST_SUITE_END();

TEST_CASE("zones: a database with no zone rows leaves the zones as they are")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    Zones zones;

    zones.list.push_back({5, "Kept", {{ZE_FOG, 10}}});
    CHECK(zones_table(zones).load_all(t.db, nullptr) == 0);
    CHECK(zones.list.size() == 1);
    CHECK(zones.find(5)->name == "Kept");
}

TEST_CASE("zones: what changes is seen once and survives world.db byte for byte")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    Zones zones;
    EncodedTable table = zones_table(zones);
    std::vector<Change> changes;

    zones.list.push_back({1, "Forest", {{ZE_FOG, 40}}});
    table.diff(changes);
    changes.clear();
    CHECK(table.diff(changes) == 0); /* nothing has changed since */

    zones.list.push_back({40, "Quote \" and,\nnewline", {{ZE_FOG, 100}}});
    zones.list.push_back({65535, "Last", {}});
    zones.list.back().indoors = true;
    zones.list[zones.list.size() - 2].climate[(size_t)Season::winter].push_back(
            {3, 2, 9, {{ZE_CLOUDS, 10, 20}, {ZE_SNOW, 30, 90}}});
    zones.list[zones.list.size() - 2].climate[(size_t)Season::winter].push_back({1, 1, 1, {}});
    zones.list[zones.list.size() - 2].climate[(size_t)Season::spring].push_back({5, 4, 4, {{ZE_RAIN, 0, 100}}});
    REQUIRE(table.diff(changes) == 1);
    CHECK(table.diff(changes) == 0); /* taken as saved */
    {
        Transaction tx(t.db);

        REQUIRE(table.write(t.db, changes.data(), changes.data() + changes.size()));
        REQUIRE(tx.commit());
    }
    Zones back;

    REQUIRE(zones_table(back).load_all(t.db, nullptr) == 1);
    CHECK(back == zones);
    CHECK(back.find(40)->name == "Quote \" and,\nnewline");
    CHECK(back.find(40)->effect(ZE_FOG)->strength == 100);
    CHECK(back.find(40)->climate[(size_t)Season::winter].size() == 2);
    CHECK(back.find(40)->climate[(size_t)Season::winter][0].effects[1].hi == 90);
    CHECK(back.find(65535)->effects.empty());
    CHECK(back.find(65535)->indoors);
    CHECK_FALSE(back.find(40)->indoors);

    zones.list.erase(zones.list.begin()); /* the first goes: its rows follow */
    changes.clear();
    REQUIRE(table.diff(changes) == 1);
    {
        Transaction tx(t.db);

        REQUIRE(table.write(t.db, changes.data(), changes.data() + changes.size()));
        REQUIRE(tx.commit());
    }
    Zones after;

    REQUIRE(zones_table(after).load_all(t.db, nullptr) == 1);
    CHECK(after == zones);
    CHECK(after.find(1) == nullptr);
}

TEST_CASE("zones: the tables refuse a zone number or a strength outside their range")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;

    CHECK_FALSE(t.db.exec("INSERT INTO zones (id, name) VALUES (0, 'x')"));
    CHECK_FALSE(t.db.exec("INSERT INTO zones (id, name) VALUES (65536, 'x')"));
    REQUIRE(t.db.exec("INSERT INTO zones (id, name) VALUES (1, 'x')"));
    CHECK_FALSE(t.db.exec("INSERT INTO zone_effects (zone, kind, strength) VALUES (1, 'fog', 101)"));
    CHECK_FALSE(t.db.exec("INSERT INTO zone_effects (zone, kind, strength) VALUES (1, 'fog', -1)"));
    CHECK(t.db.exec("INSERT INTO zone_effects (zone, kind, strength) VALUES (1, 'fog', 100)"));
    CHECK_FALSE(t.db.exec("INSERT INTO zone_effects (zone, kind, strength) VALUES (1, 'fog', 5)")); /* once a kind */
}

TEST_CASE("zones: a world from before the effect list keeps its fog as the fog effect")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;

    /* back to schema 10: one fog column on the zone */
    REQUIRE(t.db.exec("DROP TABLE areas"));
    REQUIRE(t.db.exec("DROP TABLE zone_weather"));
    REQUIRE(t.db.exec("DROP TABLE zone_ground"));
    REQUIRE(t.db.exec("DROP TABLE zone_climate_effects"));
    REQUIRE(t.db.exec("DROP TABLE zone_climate"));
    REQUIRE(t.db.exec("DROP TABLE zone_effects"));
    REQUIRE(t.db.exec("ALTER TABLE zones ADD COLUMN fog INTEGER NOT NULL DEFAULT 0"));
    REQUIRE(t.db.exec("INSERT INTO zones (id, name, fog) VALUES (1, 'Foggy', 60), (2, 'Clear', 0)"));
    for (const char *table :
         {"characters", "items", "char_templates", "item_templates"}) { /* schema 15: no alpha, no tint */
        REQUIRE(t.db.exec((std::string("ALTER TABLE ") + table + " DROP COLUMN alpha").c_str()));
        REQUIRE(t.db.exec((std::string("ALTER TABLE ") + table + " DROP COLUMN tint").c_str()));
    }
    REQUIRE(add_dropped_columns(t.db));                          /* schema 17: leftover bytes after texts */
    REQUIRE(t.db.exec("ALTER TABLE zones DROP COLUMN indoors")); /* schema 23 */
    REQUIRE(drop_decor_columns(t.db));                           /* schema 25 */
    REQUIRE(drop_own_columns(t.db));                             /* schema 27, 26 */
    REQUIRE(t.db.set_user_version(10));
    std::string msg;
    REQUIRE(db_migrate(t.db, msg));

    Zones zones;
    REQUIRE(zones_table(zones).load_all(t.db, nullptr) == 1);
    REQUIRE(zones.list.size() == 2);
    REQUIRE(zones.find(1)->effects.size() == 1);
    CHECK(zones.find(1)->effect(ZE_FOG)->strength == 60);
    CHECK(zones.find(2)->effects.empty());

    /* and the migration made the ground's table */
    ZoneGround wet{ZE_RAIN, ZE_WET, 10, 150};
    CHECK(zone_ground_table({&wet}).load_all(t.db, nullptr) == 0);
}

TEST_CASE("zones: an effect kind the code does not know is refused when loading")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    Zones zones;

    REQUIRE(t.db.exec("INSERT INTO zones (id, name) VALUES (1, 'x')"));
    REQUIRE(t.db.exec("INSERT INTO zone_effects (zone, kind, strength) VALUES (1, 'lava', 5)"));
    CHECK(zones_table(zones).load_all(t.db, nullptr) == -1);
    CHECK(zones.list.empty());
}

TEST_CASE("zones: the ground gets wet in rain, dries after it, and the version moves with each whole percent")
{
    std::vector<Zone> zones;
    zones.push_back({1, "Dry", {}});
    zones.push_back({2, "Rainy", {{ZE_RAIN, 80}}});
    ZoneGround wet{ZE_RAIN, ZE_WET, 10, 150};

    CHECK(wet.percent(2) == 0);
    CHECK(wet.version() == 0);
    for (int s = 0; s < 100; s++) { /* 80% of rain wets 0.8% a second */
        wet.advance(zones);
    }
    CHECK(wet.percent(1) == 0);
    CHECK(wet.percent(2) == 80);
    CHECK(wet.version() == 80); /* each percent was a change, and only the rainy zone's */
    for (int s = 0; s < 40; s++) {
        wet.advance(zones);
    }
    CHECK(wet.percent(2) == 100); /* it stops at 100 */

    zones[1].effects.clear(); /* the rain stops: 0.15% a second */
    const unsigned v = wet.version();
    for (int s = 0; s < 100; s++) {
        wet.advance(zones);
    }
    CHECK(wet.percent(2) == 85);
    CHECK(wet.version() > v);
    for (int s = 0; s < 1000; s++) {
        wet.advance(zones);
    }
    CHECK(wet.percent(2) == 0); /* and not below */
    wet.clear();
    CHECK(wet.percent(2) == 0);
}

TEST_CASE("zones: snow piles up slowly, melts more slowly after it stops, and is told as its own kind")
{
    std::vector<Zone> zones;
    zones.push_back({1, "Bare", {}});
    zones.push_back({2, "Snowy", {{ZE_SNOW, 80}}});
    ZoneGround snow{ZE_SNOW, ZE_SNOWCOVER, 1, 40};

    CHECK(snow.told_as() == ZE_SNOWCOVER);
    for (int s = 0; s < 600; s++) { /* ten minutes of snow 80: 0.08% a second */
        snow.advance(zones);
    }
    CHECK(snow.percent(1) == 0);
    CHECK(snow.percent(2) == 48);
    for (int s = 0; s < 1000; s++) {
        snow.advance(zones);
    }
    CHECK(snow.percent(2) == 100);

    zones[1].effects.clear(); /* the snow stops: 0.04% a second */
    for (int s = 0; s < 1000; s++) {
        snow.advance(zones);
    }
    CHECK(snow.percent(2) == 60);
}

TEST_CASE("zones: the wet and snowy ground is saved with the world and comes back")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    std::vector<Zone> zones;
    zones.push_back({2, "Stormy", {{ZE_RAIN, 80}, {ZE_SNOW, 40}}});
    ZoneGround wet{ZE_RAIN, ZE_WET, 10, 150}, snow{ZE_SNOW, ZE_SNOWCOVER, 1, 40};
    EncodedTable table = zone_ground_table({&wet, &snow});
    std::vector<Change> changes;

    CHECK(table.diff(changes) == 0); /* bare: nothing to save */
    for (int s = 0; s < 100; s++) {
        wet.advance(zones);
        snow.advance(zones);
    }
    REQUIRE(table.diff(changes) == 1);
    CHECK(table.diff(changes) == 0); /* taken as saved */
    {
        Transaction tx(t.db);

        REQUIRE(table.write(t.db, changes.data(), changes.data() + changes.size()));
        REQUIRE(tx.commit());
    }
    ZoneGround wet2{ZE_RAIN, ZE_WET, 10, 150}, snow2{ZE_SNOW, ZE_SNOWCOVER, 1, 40};
    EncodedTable back = zone_ground_table({&wet2, &snow2});
    const unsigned before = wet2.version();
    size_t rows = 0;

    REQUIRE(back.load_all(t.db, &rows) == 1);
    CHECK(rows == 2);
    CHECK(wet2.state() == wet.state());
    CHECK(snow2.state() == snow.state());
    CHECK(wet2.percent(2) > 0);
    CHECK(wet2.version() != before); /* clients are told */
    CHECK(back.diff(changes) == 0);  /* what was loaded is what is saved */

    wet.clear(); /* dried out entirely: the rows go */
    snow.clear();
    changes.clear();
    REQUIRE(table.diff(changes) == 1);
    {
        Transaction tx(t.db);

        REQUIRE(table.write(t.db, changes.data(), changes.data() + changes.size()));
        REQUIRE(tx.commit());
    }
    ZoneGround wet3{ZE_RAIN, ZE_WET, 10, 150}, snow3{ZE_SNOW, ZE_SNOWCOVER, 1, 40};

    CHECK(zone_ground_table({&wet3, &snow3}).load_all(t.db, nullptr) == 0);
}

TEST_CASE("calendar: a game year of 300 days is four seasons of 75, the edges count as their ends")
{
    CHECK(season_of(0) == Season::spring);
    CHECK(season_of(74) == Season::spring);
    CHECK(season_of(75) == Season::summer);
    CHECK(season_of(149) == Season::summer);
    CHECK(season_of(150) == Season::autumn);
    CHECK(season_of(224) == Season::autumn);
    CHECK(season_of(225) == Season::winter);
    CHECK(season_of(MD_YEAR - 1) == Season::winter);
    CHECK(season_of(-5) == Season::spring);
    CHECK(season_of(MD_YEAR + 9) == Season::winter);
    CHECK(std::string(season_name(Season::autumn)) == "autumn");
    CHECK(std::string(season_name(season_of(300))) == "winter");
}
