/*
 * Checkpoints and restore (checkpoint.cpp).
 */
#include "testutil.h"

#include <algorithm>
#include <cstring>
#include <unistd.h>

#include "server.h"
#include "checkpoint.h"
#include "config.h"
#include "world.h"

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
