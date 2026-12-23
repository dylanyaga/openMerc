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
 * Storage (storage.h): server.conf, and the game calling its hooks (a
 * recording storage around SqliteStorage, in a simulated session).
 */
#include "testutil.h"

#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>

#include "core/server.h"
#include "app/cli.h"
#include "app/app.h"
#include "storage/storage.h"
#include "storage/db/db.h"
#include "fixture.h"

TEST_CASE("storage: sqlite is the only one; any other setting is refused")
{
    TempDir d;
    Cwd cwd(d.path);

    write_file("server.conf", "");
    REQUIRE(app().config.load("server.conf") == 0);
    CHECK(storage_select());
    CHECK(std::string(storage().name()) == "sqlite");

    write_file("server.conf", "storage = sqlite\n");
    REQUIRE(app().config.load("server.conf") == 0);
    CHECK(storage_select());

    write_file("server.conf", "storage = dat\n");
    REQUIRE(app().config.load("server.conf") == 0);
    app().log.open(nullptr, false); /* the log to stdout (another test may have left a file open) */
    std::string out = capture_stdout([] { CHECK_FALSE(storage_select()); });
    CHECK(out.find("unknown storage") != std::string::npos);

    write_file("server.conf", "storage = floppy\n");
    REQUIRE(app().config.load("server.conf") == 0);
    CHECK_FALSE(storage_select());

    write_file("server.conf", "");
    REQUIRE(app().config.load("server.conf") == 0);
}

/* SqliteStorage underneath (the game needs a world); writes every call to
   a log file, one line each */
class RecordingStorage : public SqliteStorage {
  public:
    explicit RecordingStorage(FILE *f) : f_(f)
    {}

    bool open() override
    {
        fprintf(f_, "open\n");
        return SqliteStorage::open();
    }
    void sync(bool wait) override
    {
        fprintf(f_, "sync %d\n", wait);
        SqliteStorage::sync(wait);
    }
    bool close() override
    {
        fprintf(f_, "close\n");
        return SqliteStorage::close();
    }
    void player_login(int cn) override
    {
        fprintf(f_, "login %d\n", cn);
        SqliteStorage::player_login(cn);
    }
    void player_logout(int cn) override
    {
        fprintf(f_, "logout %d\n", cn);
        SqliteStorage::player_logout(cn);
    }
    void transfer(int cn, int co) override
    {
        fprintf(f_, "transfer %d %d\n", cn, co);
        SqliteStorage::transfer(cn, co);
    }

  private:
    FILE *f_;
};

TEST_CASE("storage: a session opens, logs in, saves, logs out and closes through it")
{
    TempDir d;
    pid_t pid;
    int status = -1;

    copy_world(d.path);
    write_file(d.path / "test.sim", "0    hello new\n"
                                    "2    answer\n"
                                    "40   move 520 512\n"
                                    "300  exit\n");
    fflush(nullptr);
    pid = fork();
    if (pid == 0) {
        FILE *f;
        int rc;

        if (chdir(d.path.c_str()) || !(f = fopen("calls.txt", "w"))) {
            _exit(99);
        }
        RecordingStorage rec(f);
        storage_override(&rec);
        rc = cmd_simulate(
                {.ticks = 400, .seed = 3, .script = "test.sim", .capture = "capture.bin", .log_file = "sim.log"});
        fclose(f);
        _exit(rc);
    }
    REQUIRE(pid > 0);
    waitpid(pid, &status, 0);
    REQUIRE(WIFEXITED(status));
    REQUIRE(WEXITSTATUS(status) == 0);

    std::string calls = read_file(d.path / "calls.txt");
    INFO(calls);
    CHECK(calls.rfind("open\n", 0) == 0);
    size_t login = calls.find("login ");
    size_t logout = calls.find("logout ");
    size_t close = calls.find("close\n");
    REQUIRE(login != std::string::npos);
    REQUIRE(logout != std::string::npos);
    CHECK(login < logout);
    CHECK(logout < close);
    /* the same character both times */
    int cn_in = atoi(calls.c_str() + login + 6), cn_out = atoi(calls.c_str() + logout + 7);
    CHECK(cn_in > 0);
    CHECK(cn_in == cn_out);
}

namespace {

/* runs <script> for <ticks> in <dir> in a child process (the game keeps its
   state in globals); returns the exit status */
int simulate_in(const fs::path &dir, const char *script, long ticks)
{
    pid_t pid;
    int status = -1;

    write_file(dir / "test.sim", script);
    fflush(nullptr);
    pid = fork();
    if (pid == 0) {
        if (chdir(dir.c_str())) {
            _exit(99);
        }
        _exit(cmd_simulate(
                {.ticks = ticks, .seed = 5, .script = "test.sim", .capture = "capture.bin", .log_file = "sim.log"}));
    }
    REQUIRE(pid > 0);
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

const char *const session = "0    hello new\n"
                            "2    answer\n"
                            "40   move 520 512\n"
                            "90   say hello there\n"
                            "300  exit\n";

} // namespace

namespace {

int open_fds()
{
    int n = 0;

    for ([[maybe_unused]] const auto &e : fs::directory_iterator("/proc/self/fd")) {
        n++;
    }
    return n;
}

} // namespace

TEST_CASE("simulate: a failed start closes the files it already opened")
{
    TempDir d;

    write_file(d.path / "test.sim", session);
    std::string script = (d.path / "test.sim").string(), capture = (d.path / "capture.bin").string(),
                hashes = (d.path / "no-such-dir" / "hashes.txt").string();
    int before = open_fds();

    /* the hashes file can't be made: sim_run gives up before the world is touched */
    CHECK(sim_run({.ticks = 10,
                   .seed = 1,
                   .script = script.c_str(),
                   .capture = capture.c_str(),
                   .hashes = hashes.c_str()}) == 1);
    CHECK(open_fds() == before);
}

TEST_CASE("storage: refuses a directory without a world")
{
    TempDir d;

    write_file(d.path / "server.conf", "");
    CHECK(simulate_in(d.path, session, 10) != 0);
    std::string log = read_file(d.path / "sim.log");
    CHECK(log.find("no world here") != std::string::npos);
    CHECK(log.find("merc-server init") != std::string::npos);
}

namespace {

int db_int(const fs::path &path, const char *sql)
{
    Db db;

    REQUIRE(db.open(path.c_str(), false));
    Stmt st(db, sql);
    REQUIRE(st.step());
    return st.integer(0);
}

const char *const PLAYERS = "SELECT count(*) FROM characters WHERE is_player=1 AND used!=0 AND is_body=0";

} // namespace

TEST_CASE("storage: a session ends up in world.db, saved as snapshots")
{
    TempDir a, b;

    copy_world(a.path);
    copy_world(b.path);
    write_file(a.path / "server.conf", "snapshot_seconds = 2\n");
    int players = db_int(a.path / "world.db", PLAYERS),
        ticker = db_int(a.path / "world.db", "SELECT ticker FROM globals");

    REQUIRE(simulate_in(a.path, session, 400) == 0);
    REQUIRE(simulate_in(b.path, session, 400) == 0);
    CHECK(read_file(a.path / "capture.bin") ==
          read_file(b.path / "capture.bin")); /* the snapshot rhythm changes nothing */

    std::string log = read_file(a.path / "sim.log");
    INFO(log.substr(log.size() > 3000 ? log.size() - 3000 : 0));
    CHECK(log.find("Storage sqlite: loaded globals 1") != std::string::npos);
    CHECK(log.find("Storage sqlite: the world saved in world.db") != std::string::npos);
    CHECK(log.find("failed: 0") != std::string::npos);
    CHECK(log.find("ERROR") == std::string::npos);

    CHECK(db_int(a.path / "world.db", PLAYERS) == players + 1); /* the new one */
    CHECK(db_int(a.path / "world.db", "SELECT ticker FROM globals") >= ticker + 400);
    CHECK(db_int(a.path / "world.db", "SELECT flags FROM globals") % 64 < 32); /* GF_DIRTY cleared at the end */
}

TEST_CASE("storage: a last save that fails is reported, by close() and by the command that changed the world")
{
    BlankWorld w;
    std::string log, err;

    make_item({.name = "stone", .flags = IF_TAKE, .x = 100, .y = 100});
    make_world_db();
    game().world.close();
    {
        Db db;

        REQUIRE(db.open("world.db", false));
        /* world.db takes no more changes, as on a full disk */
        for (const char *what :
             {"INSERT ON items", "UPDATE ON items", "DELETE ON items", "INSERT ON globals", "UPDATE ON globals"}) {
            std::string sql = "CREATE TRIGGER \"" + std::string(what) + "\" BEFORE " + what +
                              " BEGIN SELECT RAISE(ABORT, 'disk full'); END";

            REQUIRE(db.exec(sql.c_str()));
        }
    }

    REQUIRE(storage().open());
    CHECK(storage().close()); /* nothing changed: nothing to lose */

    log = logged([] {
        REQUIRE(storage().open());
        globals()->ticker++;
        CHECK_FALSE(storage().close());
    });
    CHECK(log.find("the last changes are NOT saved") != std::string::npos);
    CHECK(log.find("the world saved") == std::string::npos);

    CHECK(run_cli({"--data-dir", w.dir.path.string(), "wipe", "--yes"}, nullptr, &err) == 1);
}
