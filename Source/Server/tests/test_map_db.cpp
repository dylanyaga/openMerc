/*
 * The map in world.db (map_db.h): every byte of every tile survives, the
 * columns are what the schema says, and only changed chunks are written.
 */
#include "testutil.h"

#include <cstring>
#include <random>
#include <vector>

#include "db.h"
#include "db_schema.h"
#include "map_db.h"
#include "server.h"

namespace {

struct TestDb
{
	Db db;

	TestDb()
	{
		std::string msg;

		REQUIRE(db.open("world.db", true));
		REQUIRE(db_migrate(db, msg));
	}
};

size_t chunk_rows(Db &db)
{
	Stmt st(db, "SELECT count(*) FROM map_chunks");

	return(st.step() ? (size_t)st.int64(0) : 0);
}

} // namespace

TEST_CASE("map_db: a random map survives byte for byte; columns are little-endian per field")
{
	OpenWorld w;
	TestDb t;
	std::mt19937 rng(3);
	unsigned char *m = (unsigned char *)world.map.data();
	size_t chunks = 0;

	CHECK_FALSE(map_db_load_all(t.db, &chunks));       /* none yet */
	for (size_t i = 0; i<MAPSIZE; i++)
	{
		m[i] = (unsigned char)rng();
	}
	/* one chunk all zeros: no row for it */
	for (int y = 0; y<MAP_CHUNK; y++)
	{
		memset(&world.map[(size_t)y * MAPX + 5 * MAP_CHUNK], 0, MAP_CHUNK * sizeof(struct map));
	}
	std::vector<unsigned char> want(m, m + MAPSIZE);

	REQUIRE(map_db_save_all(t.db));
	CHECK(chunk_rows(t.db)==(size_t)(MAPX / MAP_CHUNK) * (MAPY / MAP_CHUNK) - 1);
	{
		/* chunk (1, 2): its first sprite is tile (32, 64)'s, its 33rd flags tile (32, 65)'s */
		Stmt st(t.db, "SELECT sprite, flags, length(ch) FROM map_chunks WHERE cx=1 AND cy=2");
		REQUIRE(st.step());
		unsigned short s;
		unsigned long long f;
		memcpy(&s, st.blob(0), 2);
		memcpy(&f, (const unsigned char *)st.blob(1) + 32 * 8, 8);
		CHECK(s==v(world.map[32 + 64 * MAPX].sprite));
		CHECK(f==v(world.map[32 + 65 * MAPX].flags));
		CHECK(st.integer(2)==MAP_CHUNK * MAP_CHUNK * 4);
	}

	memset(m, 0x77, MAPSIZE);
	REQUIRE(map_db_load_all(t.db, &chunks));
	CHECK(chunks==(size_t)(MAPX / MAP_CHUNK) * (MAPY / MAP_CHUNK) - 1);
	CHECK(memcmp(m, want.data(), MAPSIZE)==0);
}

TEST_CASE("map_db: only changed chunks are written; a rollback writes them again")
{
	OpenWorld w;
	TestDb t;
	size_t written = 0;

	REQUIRE(map_db_save_all(t.db));
	size_t rows = chunk_rows(t.db);

	REQUIRE(map_db_save_changed(t.db, &written));
	map_db_committed();
	CHECK(written==0);

	world.map[100 + 100 * MAPX].ch = 4242;          /* chunk (3, 3) */
	world.map[1000 + 1000 * MAPX].light = 9;        /* chunk (31, 31) */
	{
		Transaction tx(t.db);
		REQUIRE(map_db_save_changed(t.db, &written));
		CHECK(written==2);
	}
	map_db_rolled_back();
	REQUIRE(map_db_save_changed(t.db, &written));
	map_db_committed();
	CHECK(written==2);
	REQUIRE(map_db_save_changed(t.db, &written));
	CHECK(written==0);

	/* a chunk that became all zeros loses its row */
	for (int y = 0; y<MAP_CHUNK; y++)
	{
		memset(&world.map[(size_t)y * MAPX], 0, MAP_CHUNK * sizeof(struct map));
	}
	REQUIRE(map_db_save_changed(t.db, &written));
	map_db_committed();
	CHECK(written==1);
	CHECK(chunk_rows(t.db)==rows - 1);

	std::vector<struct map> want(world.map.data(), world.map.data() + (size_t)MAPX * MAPY);
	REQUIRE(map_db_load_all(t.db, nullptr));
	CHECK(memcmp(world.map.data(), want.data(), MAPSIZE)==0);
	CHECK(v(world.map[100 + 100 * MAPX].ch)==4242u);
}
