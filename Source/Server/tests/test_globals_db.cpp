/*
 * Globals and the ban list in world.db (globals_db.h), and through the
 * storages and import-dat / export-dat.
 */
#include "testutil.h"

#include <cstring>
#include <random>

#include "db.h"
#include "db_schema.h"
#include "globals_db.h"
#include "server.h"
#include "bans.h"
#include "storage.h"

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

void clear_bans()
{
	memset(ban, 0, sizeof(ban));
	maxban = 0;
}

} // namespace

TEST_CASE("globals_db: every field survives; the live dirty bit stays")
{
	OpenWorld w;
	TestDb t;
	std::mt19937 rng(99);
	struct global g;
	unsigned char *p = (unsigned char *)&g;

	CHECK_FALSE(globals_db_load(t.db));     /* no row yet */
	for (size_t i = 0; i<sizeof(g); i++)
	{
		p[i] = (unsigned char)rng();
	}
	g._pad_i386[0] = g._pad_i386[1] = 0;
	g.flags |= GF_DIRTY;
	*world.globals.data() = g;
	REQUIRE(globals_db_save(t.db));

	memset(world.globals.data(), 0, sizeof(struct global));     /* the live files: clean */
	REQUIRE(globals_db_load(t.db));
	struct global want = g;
	want.flags &= ~GF_DIRTY;
	CHECK(memcmp(world.globals.data(), &want, sizeof(want))==0);

	world.globals->flags |= GF_DIRTY;       /* and the other way round */
	REQUIRE(globals_db_load(t.db));
	CHECK((world.globals->flags & GF_DIRTY)!=0);
}

TEST_CASE("bans_db: positions, holes and maxban come back")
{
	TempDir d;
	Cwd cwd(d.path);
	TestDb t;

	clear_bans();
	snprintf(ban[0].creator, sizeof(ban[0].creator), "Ishtar");
	snprintf(ban[0].victim, sizeof(ban[0].victim), "Spammer");
	ban[0].addr = 0x0100007f;
	ban[1].addr = 0;                    /* deleted */
	snprintf(ban[2].victim, sizeof(ban[2].victim), "Other");
	ban[2].addr = 0x0200000a;
	maxban = 3;
	REQUIRE(bans_db_save(t.db));
	{
		Stmt st(t.db, "SELECT count(*), max(pos) FROM bans");
		REQUIRE(st.step());
		CHECK(st.integer(0)==2);
		CHECK(st.integer(1)==2);
	}
	clear_bans();
	REQUIRE(bans_db_load(t.db));
	CHECK(maxban==3);
	CHECK(std::string(ban[0].creator)=="Ishtar");
	CHECK(std::string(ban[0].victim)=="Spammer");
	CHECK(ban[0].addr==0x0100007fu);
	CHECK(ban[1].addr==0u);
	CHECK(std::string(ban[2].victim)=="Other");

	clear_bans();
	REQUIRE(bans_db_save(t.db));
	ban[5].addr = 1;
	REQUIRE(bans_db_load(t.db));        /* an empty list replaces what was there */
	CHECK(maxban==0);
	CHECK(ban[5].addr==0u);
}

TEST_CASE("import-dat / export-dat carry the globals and banlist.dat")
{
	TempDir d;
	std::string out, err;

	copy_world(d.path);
	{
		Cwd cwd(d.path);

		clear_bans();
		snprintf(ban[0].victim, sizeof(ban[0].victim), "Banned");
		ban[0].addr = 0x0300000a;
		maxban = 1;
		REQUIRE(god_write_banlist());
	}
	REQUIRE(run_cli({ "--data-dir", d.path.string(), "import-dat", "--yes" }, &out, &err)==0);
	CHECK(out.find("the globals, 1 ban list places, the templates and the map too")!=std::string::npos);
	{
		Db db;
		REQUIRE(db.open((d.path / "world.db").c_str(), false));
		Stmt st(db, "SELECT victim FROM bans");
		REQUIRE(st.step());
		CHECK(st.text(0)=="Banned");
		Stmt g(db, "SELECT count(*) FROM globals");
		REQUIRE(g.step());
		CHECK(g.integer(0)==1);
	}

	fs::remove(d.path / "banlist.dat");
	REQUIRE(run_cli({ "--data-dir", d.path.string(), "export-dat", "--yes" }, &out, &err)==0);
	CHECK(out.find("banlist.dat written")!=std::string::npos);
	{
		Cwd cwd(d.path);

		clear_bans();
		REQUIRE(god_read_banlist());
		CHECK(maxban==1);
		CHECK(std::string(ban[0].victim)=="Banned");
		clear_bans();
	}
}
