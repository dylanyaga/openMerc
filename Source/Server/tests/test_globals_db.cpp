/*
 * The globals and the ban list as tables of world.db (globals_db.h), and
 * import-dat / export-dat carrying them with the rest of the world.
 */
#include "testutil.h"

#include <cstring>
#include <random>

#include "db.h"
#include "db_schema.h"
#include "globals_db.h"
#include "server.h"
#include "bans.h"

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

bool write_diff(Db &db, SlotTable &t, size_t *n)
{
	std::vector<Change> c;
	Transaction tx(db);

	*n = t.diff(c);
	return(tx.ok() && t.write(db, c.data(), c.data() + c.size()) && tx.commit());
}

} // namespace

TEST_CASE("globals: every field survives; the live dirty bit and the padding stay")
{
	OpenWorld w;
	TestDb t;
	GlobalsTable globals;
	std::mt19937 rng(99);
	struct global g;
	size_t n = 0;

	CHECK(globals.load_all(t.db, &n)==0);      /* no row yet */
	for (size_t i = 0; i<sizeof(g); i++)
	{
		((unsigned char *)&g)[i] = (unsigned char)rng();
	}
	g.flags |= GF_DIRTY;
	*world.globals.data() = g;
	REQUIRE(globals.save_all(t.db));

	memset(world.globals.data(), 0, sizeof(struct global));     /* the live files: clean */
	world.globals->_pad_i386[0] = g._pad_i386[0];
	world.globals->_pad_i386[1] = g._pad_i386[1];
	REQUIRE(globals.load_all(t.db, &n)==1);
	struct global want = g;
	want.flags &= ~GF_DIRTY;
	CHECK(memcmp(world.globals.data(), &want, sizeof(want))==0);

	world.globals->ticker++;
	REQUIRE(write_diff(t.db, globals, &n));
	CHECK(n==1);
	REQUIRE(write_diff(t.db, globals, &n));
	CHECK(n==0);
	Stmt st(t.db, "SELECT ticker FROM globals");
	REQUIRE(st.step());
	CHECK(st.integer(0)==v(world.globals->ticker));
}

TEST_CASE("bans: positions, holes and maxban come back; changes are one change")
{
	TempDir d;
	Cwd cwd(d.path);
	TestDb t;
	BansTable bans;
	size_t n = 0;

	clear_bans();
	snprintf(ban[0].creator, sizeof(ban[0].creator), "Ishtar");
	snprintf(ban[0].victim, sizeof(ban[0].victim), "Spammer");
	ban[0].addr = 0x0100007f;
	ban[1].addr = 0;                    /* deleted */
	snprintf(ban[2].victim, sizeof(ban[2].victim), "Other");
	ban[2].addr = 0x0200000a;
	maxban = 3;
	REQUIRE(bans.save_all(t.db));
	{
		Stmt st(t.db, "SELECT count(*), max(pos) FROM bans");
		REQUIRE(st.step());
		CHECK(st.integer(0)==2);
		CHECK(st.integer(1)==2);
	}
	clear_bans();
	REQUIRE(bans.load_all(t.db, &n)==1);
	CHECK(n==2);
	CHECK(maxban==3);
	CHECK(std::string(ban[0].creator)=="Ishtar");
	CHECK(ban[0].addr==0x0100007fu);
	CHECK(ban[1].addr==0u);
	CHECK(std::string(ban[2].victim)=="Other");

	ban[0].addr = 0;                    /* unbanned */
	REQUIRE(write_diff(t.db, bans, &n));
	CHECK(n==1);
	REQUIRE(write_diff(t.db, bans, &n));
	CHECK(n==0);
	clear_bans();
	REQUIRE(bans.load_all(t.db, &n)==1);
	CHECK(n==1);
	CHECK(std::string(ban[2].victim)=="Other");

	/* no bans: an empty table, which loads as "empty" */
	clear_bans();
	REQUIRE(bans.save_all(t.db));
	ban[5].addr = 1;
	CHECK(bans.load_all(t.db, &n)==0);
	CHECK(maxban==0);
	clear_bans();
}

TEST_CASE("import-dat / export-dat: the whole world, banlist.dat included, byte for byte")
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
		clear_bans();
	}
	std::vector<std::string> before;
	for (const char *f : { "char.dat", "item.dat", "effect.dat", "tchar.dat", "titem.dat", "global.dat", "map.dat" })
	{
		before.push_back(read_file(d.path / ".dat" / f));
	}

	REQUIRE(run_cli({ "--data-dir", d.path.string(), "import-dat", "--yes" }, &out, &err)==0);
	CHECK(out.find("stored in world.db: ")==0);
	CHECK(out.find("1 ban list places")!=std::string::npos);
	{
		Db db;
		REQUIRE(db.open((d.path / "world.db").c_str(), false));
		Stmt st(db, "SELECT victim FROM bans");
		REQUIRE(st.step());
		CHECK(st.text(0)=="Banned");
	}

	/* scribble over the .dat files, then export */
	for (const char *f : { "char.dat", "item.dat", "map.dat" })
	{
		std::string junk(read_file(d.path / ".dat" / f).size(), '\x5a');
		write_file(d.path / ".dat" / f, junk);
	}
	fs::remove(d.path / "banlist.dat");
	REQUIRE(run_cli({ "--data-dir", d.path.string(), "export-dat", "--yes" }, &out, &err)==0);
	CHECK(out.find("banlist.dat written")!=std::string::npos);
	size_t i = 0;
	for (const char *f : { "char.dat", "item.dat", "effect.dat", "tchar.dat", "titem.dat", "global.dat", "map.dat" })
	{
		INFO(f);
		CHECK(read_file(d.path / ".dat" / f)==before[i++]);
	}
	{
		Cwd cwd(d.path);

		clear_bans();
		REQUIRE(god_read_banlist());
		CHECK(maxban==1);
		CHECK(std::string(ban[0].victim)=="Banned");
		clear_bans();
	}
}
