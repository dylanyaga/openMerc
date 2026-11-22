/*
 * RecordTable (record_db.h: arrays of records as tables, saving only what
 * changed) and the templates in world.db (template_db.h).
 */
#include "testutil.h"

#include <cstring>
#include <random>
#include <vector>

#include "db.h"
#include "db_schema.h"
#include "record_db.h"
#include "record_fields.h"
#include "template_db.h"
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

void random_record(struct character &c, std::mt19937 &rng)
{
	for (size_t i = 0; i<sizeof(c); i++)
	{
		((unsigned char *)&c)[i] = (unsigned char)rng();
	}
}

void random_record(struct item &x, std::mt19937 &rng)
{
	for (size_t i = 0; i<sizeof(x); i++)
	{
		((unsigned char *)&x)[i] = (unsigned char)rng();
	}
}

size_t rows(Db &db, const char *table)
{
	Stmt st(db, (std::string("SELECT count(*) FROM ") + table).c_str());

	return(st.step() ? (size_t)st.int64(0) : 0);
}

} // namespace

TEST_CASE("RecordTable: random records of every field survive; only changes are written")
{
	TempDir d;
	Cwd cwd(d.path);
	TestDb t;
	std::mt19937 rng(7);
	const size_t n = 6;
	std::vector<struct character> a(n), back(n);
	RecordTable table("char_templates", character_fields, character_field_count, sizeof(struct character), n);
	size_t written = 0, got = 0;

	for (auto &c : a)
	{
		random_record(c, rng);
	}
	memset(&a[2], 0, sizeof(a[2]));         /* an empty slot: no row */
	REQUIRE(table.save_all(t.db, a.data()));
	CHECK(rows(t.db, "char_templates")==n - 1);

	REQUIRE(table.load_all(t.db, back.data(), &got));
	CHECK(got==n - 1);
	CHECK(memcmp(a.data(), back.data(), n * sizeof(struct character))==0);   /* every field is in the table */

	/* nothing changed: nothing written */
	REQUIRE(table.save_changed(t.db, a.data(), &written));
	table.committed();
	CHECK(written==0);

	/* one changed, one emptied, one filled */
	a[0].points_tot = 12345;
	memset(&a[4], 0, sizeof(a[4]));
	random_record(a[2], rng);
	{
		Transaction tx(t.db);
		REQUIRE(table.save_changed(t.db, a.data(), &written));
		CHECK(written==3);
		/* no commit: rolled back, so the next save writes them again */
	}
	table.rolled_back();
	CHECK(rows(t.db, "char_templates")==n - 1);
	REQUIRE(table.save_changed(t.db, a.data(), &written));
	table.committed();
	CHECK(written==3);
	CHECK(rows(t.db, "char_templates")==n - 1);       /* +1 filled, -1 emptied */
	REQUIRE(table.save_changed(t.db, a.data(), &written));
	CHECK(written==0);

	REQUIRE(table.load_all(t.db, back.data(), &got));
	CHECK(memcmp(a.data(), back.data(), n * sizeof(struct character))==0);
}

TEST_CASE("RecordTable: every item field survives")
{
	TempDir d;
	Cwd cwd(d.path);
	TestDb t;
	std::mt19937 rng(8);
	std::vector<struct item> a(4), back(4);
	RecordTable table("item_templates", item_record_fields, item_record_field_count, sizeof(struct item), 4);

	for (auto &x : a)
	{
		random_record(x, rng);
	}
	REQUIRE(table.save_all(t.db, a.data()));
	REQUIRE(table.load_all(t.db, back.data(), nullptr));
	CHECK(memcmp(a.data(), back.data(), 4 * sizeof(struct item))==0);
}

TEST_CASE("templates_db: the world's templates round-trip; a changed one is saved alone")
{
	OpenWorld w;
	TestDb t;
	size_t got = 0, written = 0;
	std::vector<struct character> chars(world.char_templates.data(), world.char_templates.data() + MAXTCHARS);
	std::vector<struct item> items(world.item_templates.data(), world.item_templates.data() + MAXTITEM);

	CHECK_FALSE(templates_db_load_all(t.db, &got));    /* none yet */
	REQUIRE(templates_db_save_all(t.db));
	memset(world.char_templates.data(), 0, sizeof(struct character) * MAXTCHARS);
	REQUIRE(templates_db_load_all(t.db, &got));
	CHECK(got>1000);
	for (int n = 0; n<MAXTCHARS; n++)
	{
		struct character a = chars[n], b = world.char_templates[n];

		INFO("template " << n);
		CHECK(memcmp(&a, &b, sizeof(a))==0);
	}
	for (int n = 0; n<MAXTITEM; n++)
	{
		struct item a = items[n], b = world.item_templates[n];

		INFO("item template " << n);
		CHECK(memcmp(&a, &b, sizeof(a))==0);
	}

	world.char_templates[1].points_tot += 1;
	REQUIRE(templates_db_save_changed(t.db, &written));
	templates_db_committed();
	CHECK(written==1);
	Stmt st(t.db, "SELECT points_tot FROM char_templates WHERE id=1");
	REQUIRE(st.step());
	CHECK(st.integer(0)==v(world.char_templates[1].points_tot));
}
