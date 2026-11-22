/*
 * Checkpoints and restore (checkpoint.cpp).
 */
#include "testutil.h"

#include <algorithm>
#include <cstring>
#include <unistd.h>

#include "db.h"
#include "db_schema.h"
#include "world_db.h"
#include "server.h"
#include "checkpoint.h"
#include "config.h"
#include "world.h"
#include "storage.h"

static std::vector<fs::path> checkpoints(void)
{
	std::vector<fs::path> out;

	if (fs::exists(".checkpoint"))
	{
		for (const auto &e : fs::directory_iterator(".checkpoint"))
		{
			if (e.path().filename().string().rfind("ckpt-", 0)==0)
			{
				out.push_back(e.path());
			}
		}
	}
	std::sort(out.begin(), out.end());
	return(out);
}

static void take(void)
{
	REQUIRE(checkpoint_now());
	checkpoint_finish();
	usleep(1100000);        /* checkpoint names have one-second times (plus the tick) */
}

TEST_CASE("checkpoint: a copy of every file, GF_DIRTY cleared, written atomically")
{
	OpenWorld w;

	write_file("server.conf", "checkpoint_keep = 2\n");
	config_load_quiet();
	checkpoint_configure();
	world.globals->flags |= GF_DIRTY;           /* as while the server runs */
	strcpy(world.chars[1].name, "Checkpointed");
	take();

	auto all = checkpoints();
	REQUIRE(all.size()==1);
	CHECK(fs::exists(all[0] / "MANIFEST"));
	CHECK(read_file(all[0] / "MANIFEST").find("char.dat")!=std::string::npos);
	CHECK(fs::file_size(all[0] / "char.dat")==CHARSIZE);
	CHECK(fs::file_size(all[0] / "map.dat")==MAPSIZE);
	CHECK(memcmp(read_file(all[0] / "char.dat").data(), world.chars.data(), CHARSIZE)==0);
	CHECK(memcmp(read_file(all[0] / "item.dat").data(), world.items.data(), ITEMSIZE)==0);

	std::string g = read_file(all[0] / "global.dat");
	REQUIRE(g.size()==sizeof(struct global));
	CHECK((((const struct global *)g.data())->flags & GF_DIRTY)==0);   /* restored = clean */
	CHECK((world.globals->flags & GF_DIRTY)!=0);                               /* live: untouched */

	/* no temporary directory left over */
	for (const auto &e : fs::directory_iterator(".checkpoint"))
	{
		CHECK(e.path().filename().string().rfind(".tmp-", 0)!=0);
	}

	/* checkpoint_keep = 2: older ones are pruned */
	take();
	take();
	CHECK(checkpoints().size()==2);
	CHECK(checkpoints().back().string()>all[0].string());
}

TEST_CASE("restore: the newest checkpoint back into .dat, the live files moved aside")
{
	OpenWorld w;
	std::string out, newest;
	char name[128];
	long age;

	write_file("server.conf", "checkpoint_keep = 4\n");
	config_load_quiet();
	checkpoint_configure();
	strcpy(world.chars[1].name, "AtCheckpoint");
	take();
	REQUIRE(checkpoint_newest(name, sizeof(name), &age));
	CHECK(age<5);
	newest = name;

	strcpy(world.chars[1].name, "AfterCrash");   /* the world goes on, then "crashes" */
	world.close();

	out = capture_stdout([] { CHECK(cmd_restore("list")==0); });
	CHECK(out.find(newest)!=std::string::npos);

	char moved[256] = "";
	out = capture_stdout([&] { CHECK(cmd_restore(nullptr, moved, sizeof(moved))==0); });
	CHECK(out.find("Restored " + newest)!=std::string::npos);
	CHECK(std::string(moved).rfind(".checkpoint/replaced-", 0)==0);
	/* every file keeps its length (the repo's global.dat is padded to 4 KB) */
	CHECK(fs::file_size(".dat/global.dat")==fs::file_size(source_dir() / ".dat/global.dat"));
	CHECK(fs::file_size(".dat/char.dat")==fs::file_size(source_dir() / ".dat/char.dat"));
	REQUIRE(world.open());
	CHECK(std::string(world.chars[1].name)=="AtCheckpoint");

	/* the replaced files are kept */
	bool kept = false;
	for (const auto &e : fs::directory_iterator(".checkpoint"))
	{
		if (e.path().filename().string().rfind("replaced-", 0)==0)
		{
			kept = read_file(e.path() / "char.dat").find("AfterCrash")!=std::string::npos;
		}
	}
	CHECK(kept);
}

TEST_CASE("restore: refuses unknown and incomplete checkpoints")
{
	OpenWorld w;
	std::string err;

	err = capture_stderr([] { CHECK(cmd_restore(nullptr)==1); });     /* none yet */
	CHECK(err.find("no checkpoints")!=std::string::npos);

	config_load_quiet();
	checkpoint_configure();
	take();
	err = capture_stderr([] { CHECK(cmd_restore("ckpt-nosuch")==1); });
	CHECK(err.find("no checkpoint ckpt-nosuch")!=std::string::npos);

	auto all = checkpoints();
	REQUIRE(all.size()==1);
	fs::resize_file(all[0] / "item.dat", 100);         /* damaged */
	err = capture_stderr([] { CHECK(cmd_restore(nullptr)==1); });
	CHECK(err.find("incomplete")!=std::string::npos);
	CHECK(fs::file_size(".dat/item.dat")==ITEMSIZE);    /* live files untouched */
}

namespace {

/* the world in world.db (as import-dat makes it) and storage = sqlite;
   back to dat (and no server.conf) at the end */
struct SqliteWorld
{
	explicit SqliteWorld(const char *conf)
	{
		Db db;
		std::string msg;
		WorldTables tables = world_tables();

		REQUIRE(db.open("world.db", true));
		REQUIRE(db_migrate(db, msg));
		REQUIRE(world_db_save_all(db, tables, msg));
		write_file("server.conf", std::string("storage = sqlite\n") + conf);
		config_load_quiet();
		REQUIRE(storage_select());
		checkpoint_configure();
	}
	~SqliteWorld()
	{
		write_file("server.conf", "");
		config_load_quiet();
		storage_select();
	}
};

int db_count(const char *path, const char *sql)
{
	Db db;

	REQUIRE(db.open(path, false));
	Stmt st(db, sql);
	REQUIRE(st.step());
	return(st.integer(0));
}

} // namespace

TEST_CASE("checkpoint, storage sqlite: a backup of world.db; restore puts it back")
{
	OpenWorld w;
	SqliteWorld s("checkpoint_keep = 2\n");
	std::string out;
	int chars = db_count("world.db", "SELECT count(*) FROM characters");

	take();
	auto all = checkpoints();
	REQUIRE(all.size()==1);
	CHECK(fs::exists(all[0] / "world.db"));
	CHECK_FALSE(fs::exists(all[0] / "world.db-wal"));    /* one self-contained file */
	CHECK_FALSE(fs::exists(all[0] / "char.dat"));
	CHECK(read_file(all[0] / "MANIFEST").find("storage sqlite")!=std::string::npos);
	CHECK(db_count((all[0] / "world.db").c_str(), "SELECT count(*) FROM characters")==chars);

	/* the world goes on (a character disappears), then is restored */
	{
		Db db;
		REQUIRE(db.open("world.db", false));
		REQUIRE(db.exec("DELETE FROM characters WHERE id=1"));
	}
	CHECK(db_count("world.db", "SELECT count(*) FROM characters")==chars - 1);
	out = capture_stdout([] { CHECK(cmd_restore("list")==0); });
	CHECK(out.find("database")!=std::string::npos);
	char moved[256] = "";
	out = capture_stdout([&] { CHECK(cmd_restore(nullptr, moved, sizeof(moved))==0); });
	CHECK(out.find("(the database)")!=std::string::npos);
	CHECK(db_count("world.db", "SELECT count(*) FROM characters")==chars);
	CHECK(db_count((fs::path(moved) / "world.db").c_str(), "SELECT count(*) FROM characters")==chars - 1);
}

TEST_CASE("restore, storage sqlite: picks a database checkpoint; refuses a damaged one")
{
	OpenWorld w;
	std::string err;

	config_load_quiet();
	checkpoint_configure();
	take();                                     /* a .dat checkpoint (storage = dat) */
	SqliteWorld s("");
	err = capture_stderr([] { CHECK(cmd_restore(nullptr)==1); });
	CHECK(err.find("no checkpoint of the database")!=std::string::npos);

	take();
	auto all = checkpoints();
	REQUIRE(all.size()==2);
	write_file(all[1] / "world.db", "not a database at all");
	err = capture_stderr([] { CHECK(cmd_restore(nullptr)==1); });
	CHECK(err.find("damaged")!=std::string::npos);
}
