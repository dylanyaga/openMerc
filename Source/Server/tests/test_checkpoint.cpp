/*
 * Checkpoints and restore (checkpoint.cpp).
 */
#include "testutil.h"

#include <algorithm>
#include <cstring>
#include <unistd.h>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "core/server.h"
#include "storage/checkpoint.h"
#include "app/app.h"
#include "core/world.h"

static std::vector<fs::path> checkpoints(void)
{
    std::vector<fs::path> out;

    if (fs::exists(".checkpoint")) {
        for (const auto &e : fs::directory_iterator(".checkpoint")) {
            if (e.path().filename().string().rfind("ckpt-", 0) == 0) {
                out.push_back(e.path());
            }
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

static void take(void)
{
    REQUIRE(checkpoint_now());
    checkpoint_finish();
    usleep(1100000); /* checkpoint names have one-second times (plus the tick) */
}

namespace {

int db_count(const char *path, const char *sql)
{
    Db db;

    REQUIRE(db.open(path, false));
    Stmt st(db, sql);
    REQUIRE(st.step());
    return st.integer(0);
}

} // namespace

TEST_CASE("checkpoint: a backup of world.db, written atomically, the oldest pruned")
{
    OpenWorld w;
    int chars = db_count("world.db", "SELECT count(*) FROM characters");

    write_file("server.conf", "checkpoint_keep = 2\n");
    app().config.load_quiet();
    checkpoint_configure();
    take();

    auto all = checkpoints();
    REQUIRE(all.size() == 1);
    CHECK(fs::exists(all[0] / "world.db"));
    CHECK_FALSE(fs::exists(all[0] / "world.db-wal")); /* one self-contained file */
    CHECK(read_file(all[0] / "MANIFEST").find("ticker") != std::string::npos);
    CHECK(db_count((all[0] / "world.db").c_str(), "SELECT count(*) FROM characters") == chars);
    for (const auto &e : fs::directory_iterator(".checkpoint")) {
        CHECK(e.path().filename().string().rfind(".tmp-", 0) != 0); /* nothing half-written left */
    }

    take();
    take();
    CHECK(checkpoints().size() == 2);
    CHECK(checkpoints().back().string() > all[0].string());
}

TEST_CASE("restore: the newest checkpoint back as world.db, the live one moved aside")
{
    OpenWorld w;
    std::string out, newest;
    char name[128];
    long age;
    int chars = db_count("world.db", "SELECT count(*) FROM characters");

    app().config.load_quiet();
    checkpoint_configure();
    take();
    REQUIRE(checkpoint_newest(name, sizeof(name), &age));
    CHECK(age < 5);
    newest = name;

    /* the world goes on (a character disappears), then is restored */
    {
        Db db;
        REQUIRE(db.open("world.db", false));
        REQUIRE(db.exec("DELETE FROM characters WHERE id=1"));
    }
    out = capture_stdout([] { CHECK(cmd_restore("list") == 0); });
    CHECK(out.find(newest) != std::string::npos);
    char moved[256] = "";
    out = capture_stdout([&] { CHECK(cmd_restore(nullptr, moved, sizeof(moved)) == 0); });
    CHECK(out.find("Restored " + newest + " (the database)") != std::string::npos);
    CHECK(std::string(moved).rfind(".checkpoint/replaced-", 0) == 0);
    CHECK(db_count("world.db", "SELECT count(*) FROM characters") == chars);
    CHECK(db_count((fs::path(moved) / "world.db").c_str(), "SELECT count(*) FROM characters") == chars - 1);
}

TEST_CASE("restore: refuses unknown and damaged checkpoints; old .dat ones go to import-dat")
{
    OpenWorld w;
    std::string err, out;

    err = capture_stderr([] { CHECK(cmd_restore(nullptr) == 1); }); /* none yet */
    CHECK(err.find("no checkpoints") != std::string::npos);

    /* one from before the database: the seven .dat files */
    fs::create_directories(".checkpoint/ckpt-20200101-000000Z-t1");
    write_file(".checkpoint/ckpt-20200101-000000Z-t1/char.dat", "old");
    err = capture_stderr([] { CHECK(cmd_restore(nullptr) == 1); });
    CHECK(err.find("no checkpoint of the database") != std::string::npos);
    err = capture_stderr([] { CHECK(cmd_restore("ckpt-20200101-000000Z-t1") == 1); });
    CHECK(err.find("merc-server import-dat .checkpoint/ckpt-20200101-000000Z-t1") != std::string::npos);
    out = capture_stdout([] { CHECK(cmd_restore("list") == 0); });
    CHECK(out.find("old .dat files") != std::string::npos);

    app().config.load_quiet();
    checkpoint_configure();
    take();
    err = capture_stderr([] { CHECK(cmd_restore("ckpt-nosuch") == 1); });
    CHECK(err.find("no checkpoint ckpt-nosuch") != std::string::npos);

    auto all = checkpoints();
    REQUIRE(all.size() == 2);
    std::string live = read_file("world.db");
    write_file(all[1] / "world.db", "not a database at all");
    err = capture_stderr([] { CHECK(cmd_restore(nullptr) == 1); });
    CHECK(err.find("damaged") != std::string::npos);
    CHECK(read_file("world.db") == live); /* untouched */
}
