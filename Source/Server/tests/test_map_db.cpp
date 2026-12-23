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
 * The map in world.db (map_db.h): every byte of every tile survives, the
 * columns are what the schema says, and diff finds exactly the changed
 * chunks.
 */
#include "testutil.h"

#include <cstring>
#include <random>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/map_db.h"
#include "core/server.h"
#include "fixture.h"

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

size_t chunk_rows(Db &db)
{
    Stmt st(db, "SELECT count(*) FROM map_chunks");

    return st.step() ? (size_t)st.int64(0) : 0;
}

bool write_diff(Db &db, SlotTable &t, size_t *n)
{
    std::vector<Change> c;
    Transaction tx(db);

    *n = t.diff(c);
    return tx.ok() && t.write(db, c.data(), c.data() + c.size()) && tx.commit();
}

const size_t CHUNKS = (size_t)(MAPX / MAP_CHUNK) * (MAPY / MAP_CHUNK);

} // namespace

TEST_CASE("map_db: a random map survives byte for byte; columns are little-endian per field")
{
    BlankWorld w;
    TestDb t;
    MapTable table;
    std::mt19937 rng(3);
    unsigned char *m = (unsigned char *)world.map.data();
    size_t chunks = 0;

    CHECK(table.load_all(t.db, &chunks) == 0); /* none yet */
    for (size_t i = 0; i < MAPSIZE; i++) {
        m[i] = (unsigned char)rng();
    }
    for (int y = 0; y < MAP_CHUNK; y++) /* chunk (5, 0) all zeros: no row */
    {
        memset(&world.map[(size_t)y * MAPX + 5 * MAP_CHUNK], 0, MAP_CHUNK * sizeof(struct map));
    }
    std::vector<struct map> want(world.map.data(), world.map.data() + (size_t)MAPX * MAPY);

    REQUIRE(table.save_all(t.db));
    CHECK(chunk_rows(t.db) == CHUNKS - 1);
    {
        /* chunk (1, 2): its first sprite is tile (32, 64)'s, its 33rd flags tile (32, 65)'s */
        Stmt st(t.db, "SELECT sprite, flags, length(ch) FROM map_chunks WHERE cx=1 AND cy=2");
        REQUIRE(st.step());
        unsigned short s;
        unsigned long long f;
        memcpy(&s, st.blob(0), 2);
        memcpy(&f, (const unsigned char *)st.blob(1) + 32 * 8, 8);
        CHECK(s == v(world.map[32 + 64 * MAPX].sprite));
        CHECK(f == v(world.map[32 + 65 * MAPX].flags));
        CHECK(st.integer(2) == MAP_CHUNK * MAP_CHUNK * 4);
    }

    memset(m, 0x77, MAPSIZE);
    REQUIRE(table.load_all(t.db, &chunks) == 1);
    CHECK(chunks == CHUNKS - 1);
    bool same = true; /* the padding between a tile's fields is not stored */
    for (size_t k = 0; k < want.size() && same; k++) {
        std::string x, y;

        map_stored_bytes(want[k], x);
        map_stored_bytes(world.map[k], y);
        same = x == y;
    }
    CHECK(same);
}

TEST_CASE("map_db: a world from before the zone column gets zone 0 everywhere and keeps its tiles")
{
    BlankWorld w;
    TestDb t;
    MapTable table;
    size_t chunks = 0;

    world.map[40 + 70 * MAPX].sprite = 1234;
    world.map[40 + 70 * MAPX].zone = 9;
    REQUIRE(table.save_all(t.db));

    /* take the database back to schema 8: no zone column */
    REQUIRE(t.db.exec("ALTER TABLE map_chunks DROP COLUMN zone"));
    REQUIRE(drop_decor_columns(t.db)); /* schema 25 */
    REQUIRE(t.db.exec("DROP TABLE zone_weather"));
    REQUIRE(t.db.exec("DROP TABLE zone_ground"));
    REQUIRE(t.db.exec("DROP TABLE zone_climate_effects"));
    REQUIRE(t.db.exec("DROP TABLE zone_climate"));
    REQUIRE(t.db.exec("DROP TABLE zone_effects"));
    REQUIRE(t.db.exec("DROP TABLE areas"));
    REQUIRE(t.db.exec("DROP TABLE zones"));
    for (const char *tbl :
         {"characters", "items", "char_templates", "item_templates"}) { /* schema 15: no alpha, no tint */
        REQUIRE(t.db.exec((std::string("ALTER TABLE ") + tbl + " DROP COLUMN alpha").c_str()));
        REQUIRE(t.db.exec((std::string("ALTER TABLE ") + tbl + " DROP COLUMN tint").c_str()));
    }
    REQUIRE(add_dropped_columns(t.db)); /* schema 17: leftover bytes after texts */
    REQUIRE(drop_own_columns(t.db));    /* schema 27, 26 */
    REQUIRE(t.db.set_user_version(8));
    std::string msg;
    REQUIRE(db_migrate(t.db, msg));
    CHECK(t.db.user_version() == db_schema_version());

    memset(world.map.data(), 0x55, MAPSIZE);
    REQUIRE(table.load_all(t.db, &chunks) == 1);
    CHECK(world.map[40 + 70 * MAPX].sprite == 1234);
    CHECK(world.map[40 + 70 * MAPX].zone == 0);
    CHECK(world.map[41 + 70 * MAPX].zone == 0);
}

TEST_CASE("map_db: a world from before the decorations has none and moves no item, and stores them from then on")
{
    BlankWorld w;
    TestDb t;
    MapTable table;
    struct map &tile = world.map[40 + 70 * MAPX];

    tile.sprite = 1234;
    tile.decor = 40000;
    tile.decor_x = -16;
    tile.item_y = -20;
    REQUIRE(table.save_all(t.db));
    REQUIRE(drop_decor_columns(t.db));
    REQUIRE(drop_own_columns(t.db)); /* schema 27, 26 */
    REQUIRE(t.db.set_user_version(24));
    std::string msg;
    REQUIRE(db_migrate(t.db, msg));
    REQUIRE(table.load_all(t.db, nullptr) == 1);
    CHECK(tile.sprite == 1234);
    CHECK(tile.decor == 0);
    CHECK(tile.decor_x == 0);
    CHECK(tile.item_y == 0);

    tile.decor = 40000;
    tile.decor_x = -16;
    tile.decor_y = 8;
    tile.item_x = 3;
    tile.item_y = -20;
    size_t n = 0;
    REQUIRE(write_diff(t.db, table, &n));
    CHECK(n == 1);
    tile = {};
    REQUIRE(table.load_all(t.db, nullptr) == 1);
    CHECK(tile.decor == 40000);
    CHECK(tile.decor_x == -16);
    CHECK(tile.decor_y == 8);
    CHECK(tile.item_x == 3);
    CHECK(tile.item_y == -20);
}

TEST_CASE("map_db: diff finds the changed chunks once; an emptied chunk loses its row")
{
    BlankWorld w;
    TestDb t;
    MapTable table;
    size_t n = 0;

    REQUIRE(table.save_all(t.db));
    size_t rows = chunk_rows(t.db);
    REQUIRE(write_diff(t.db, table, &n));
    CHECK(n == 0);

    world.map[100 + 100 * MAPX].ch = 4242;   /* chunk (3, 3) */
    world.map[1000 + 1000 * MAPX].light = 9; /* chunk (31, 31) */
    REQUIRE(write_diff(t.db, table, &n));
    CHECK(n == 2);
    REQUIRE(write_diff(t.db, table, &n));
    CHECK(n == 0);

    for (int y = 0; y < MAP_CHUNK; y++) {
        memset(&world.map[(size_t)y * MAPX], 0, MAP_CHUNK * sizeof(struct map));
    }
    REQUIRE(write_diff(t.db, table, &n));
    CHECK(n == 1);
    CHECK(chunk_rows(t.db) == rows - 1);

    std::vector<struct map> want(world.map.data(), world.map.data() + (size_t)MAPX * MAPY);
    REQUIRE(table.load_all(t.db, nullptr) == 1);
    CHECK(memcmp(world.map.data(), want.data(), MAPSIZE) == 0);
    CHECK(v(world.map[100 + 100 * MAPX].ch) == 4242u);
}
