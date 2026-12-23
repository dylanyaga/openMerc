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
 * The merc-server command line (cli.cpp), run in-process.
 */
#include "testutil.h"

#include <cstdlib>
#include <fstream>
#include <thread>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "storage/db/db.h"
#include "app/console.h"
#include "core/server.h"
#include "fixture.h"

namespace {

/* a data directory with a small world (a player Ann, two monsters' templates) for commands that open it themselves */
struct WorldOnDisk {
    SavedWorld saved;
    fs::path path = saved.blank.dir.path;

    WorldOnDisk()
    {
        define_char_template(7, {.name = "Spider", .flags = CF_RESPAWN});
        define_char_template(51, {.name = "Gatekeeper", .flags = CF_RESPAWN});
        make_world_db();
        game().world.close();
    }
};

} // namespace

TEST_CASE("cli: usage, help, version")
{
    std::string out, err;

    CHECK(run_cli({}, &out, &err) == 2);
    CHECK(has(err, "Usage: merc-server <command>"));
    CHECK(run_cli({"--help"}, &out) == 0);
    CHECK(has(out, "serve"));
    CHECK(has(out, "restore"));
    CHECK(run_cli({"help", "serve"}, &out) == 0);
    CHECK(has(out, "--allow-dirty"));
    CHECK(run_cli({"serve", "--help"}, &out) == 0);
    CHECK(has(out, "--port"));
    CHECK(run_cli({"--version"}, &out) == 0);
    CHECK(has(out, "merc-server 2."));
}

TEST_CASE("cli: bad command lines exit 2 with a reason")
{
    WorldOnDisk d; /* so only the command line is wrong */
    std::string err;

    CHECK(run_cli({"frobnicate"}, nullptr, &err) == 2);
    CHECK(has(err, "unknown command \"frobnicate\""));
    CHECK(run_cli({"console"}, nullptr, &err) == 2);
    CHECK(has(err, "\"console\" is now \"merc-server serve\""));
    CHECK(run_cli({"pop"}, nullptr, &err) == 2);
    CHECK(has(err, "populate"));
    CHECK(run_cli({"serve", "--foreground"}, nullptr, &err) == 2);
    CHECK(has(err, "--foreground is gone"));
    CHECK(run_cli({"serve", "--nosuch"}, nullptr, &err) == 2);
    CHECK(has(err, "unknown option --nosuch"));
    CHECK(run_cli({"serve", "--ticks", "5"}, nullptr, &err) == 2);
    CHECK(has(err, "serve does not take --ticks"));
    CHECK(run_cli({"serve", "--port", "99999"}, nullptr, &err) == 2);
    CHECK(run_cli({"serve", "--port"}, nullptr, &err) == 2);
    CHECK(has(err, "--port needs a value"));
    CHECK(run_cli({"simulate"}, nullptr, &err) == 2);
    CHECK(has(err, "needs --ticks and --seed"));
    CHECK(run_cli({"reset-password"}, nullptr, &err) == 2);
    CHECK(run_cli({"help", "nosuch"}, nullptr, &err) == 2);
    CHECK(run_cli({"load-chars"}, nullptr, &err) == 2);
    CHECK(has(err, "the per-player backup (.tmp/<cn>.chdat) is gone"));
    CHECK(run_cli({"export-dat"}, nullptr, &err) == 2);
    CHECK(has(err, "the .dat files are gone"));
    CHECK(run_cli({"import-dat"}, nullptr, &err) == 2);
    CHECK(has(err, "can no longer be brought in"));
    CHECK(run_cli({"--allow-dirty=yes", "serve"}, nullptr, &err) == 2);
    CHECK(has(err, "takes no value"));
}

TEST_CASE("cli: the data directory: --data-dir, MERC_DATA_DIR, no world")
{
    TempDir empty;
    std::string err, out;

    CHECK(run_cli({"--data-dir", "/nonexistent-dir", "status"}, nullptr, &err) == 1);
    CHECK(has(err, "/nonexistent-dir"));
    CHECK(run_cli({"--data-dir", empty.path.string(), "status"}, nullptr, &err) == 1);
    CHECK(has(err, "no world here"));
    TempDir broken; /* a world.db that is no database: the admin commands can't load it */
    write_file(broken.path / "world.db", "not a database\n");
    for (const char *cmd : {"reset-password", "respawn"}) {
        INFO(cmd);
        CHECK(run_cli({"--data-dir", empty.path.string(), cmd, "Ann"}, nullptr, &err) == 1);
        CHECK(has(err, "no world here"));
        CHECK(run_cli({"--data-dir", broken.path.string(), cmd, "Ann"}, nullptr, &err) == 1);
    }

    setenv("MERC_DATA_DIR", "/nonexistent-env-dir", 1);
    CHECK(run_cli({"status"}, nullptr, &err) == 1);
    CHECK(has(err, "(MERC_DATA_DIR)"));
    unsetenv("MERC_DATA_DIR");
}

TEST_CASE("cli: init, then status on the new world")
{
    TempDir d;
    fs::path w = d.path / "world";
    std::string out, err;

    REQUIRE(run_cli({"init", w.string(), "--from", source_dir().string()}, &out, &err) == 0);
    CHECK(fs::exists(w / "world.db"));
    CHECK_FALSE(fs::exists(w / ".dat"));
    CHECK(fs::exists(w / ".save"));
    CHECK(fs::exists(w / "badwords.txt"));
    CHECK(fs::exists(w / "server.conf"));
    CHECK((fs::status(w / "server.conf").permissions() & fs::perms::group_read) == fs::perms::none);

    CHECK(run_cli({"init", w.string(), "--from", source_dir().string()}, nullptr, &err) == 1);
    CHECK(has(err, "already holds a world"));
    CHECK(run_cli({"init", (d.path / "x").string(), "--from", d.path.string()}, nullptr, &err) == 1);
    CHECK(has(err, "no content/ in"));

    CHECK(run_cli({"--data-dir", w.string(), "status"}, &out) == 3); /* 3 = not running */
    CHECK(has(out, "No server is running"));
    CHECK(has(out, "shut down cleanly"));

    setenv("MERC_DATA_DIR", w.string().c_str(), 1);
    CHECK(run_cli({"status"}, &out) == 3);
    unsetenv("MERC_DATA_DIR");

    CHECK(run_cli({"--data-dir", w.string(), "stop"}, nullptr, &err) == 1);
    CHECK(has(err, "no server is running"));
    CHECK(run_cli({"--data-dir", w.string(), "attach"}, nullptr, &err) == 1);
    CHECK(run_cli({"--data-dir", w.string(), "restore", "list"}, &out) == 0);
    CHECK(has(out, "No checkpoints"));
}

TEST_CASE("cli: world-changing commands need a confirmation")
{
    WorldOnDisk d;
    std::string err;

    if (isatty(0)) {
        MESSAGE("stdin is a terminal: skipped (make test runs the tests with stdin from /dev/null)");
        return;
    }
    std::string before = read_file(d.path / "world.db");
    for (const char *cmd : {"wipe", "remove", "populate", "load-content", "reload-content", "restore"}) {
        CHECK(run_cli({"--data-dir", d.path.string(), cmd}, nullptr, &err) == 2);
        CHECK(has(err, "confirm it with --yes"));
    }
    CHECK(read_file(d.path / "world.db") == before); /* nothing changed */
}

static long long db_value(const fs::path &db_path, const char *sql)
{
    Db db;

    REQUIRE(db.open(db_path.c_str(), false));
    Stmt st(db, sql);
    REQUIRE(st.step());
    return st.int64(0);
}

TEST_CASE("cli: reset-password and respawn on world.db (no server running)")
{
    WorldOnDisk d;
    std::string out, err;
    fs::path db = d.path / "world.db";

    CHECK(run_cli({"--data-dir", d.path.string(), "reset-password", "Nosuchnamezz"}, nullptr, &err) == 1);
    CHECK(has(err, "no player named"));
    long long pass1 = db_value(db, "SELECT pass1 FROM characters WHERE name='Ann'");
    CHECK(run_cli({"--data-dir", d.path.string(), "reset-password", "Ann"}, &out) == 0);
    CHECK(has(out, "Ann"));
    CHECK(db_value(db, "SELECT pass1 FROM characters WHERE name='Ann'") != pass1); /* saved */

    CHECK(run_cli({"--data-dir", d.path.string(), "respawn", "Gatekeeper"}, &out) == 0);
    CHECK(has(out, "51: Gatekeeper"));
    CHECK(run_cli({"--data-dir", d.path.string(), "respawn", "7"}, &out) == 0);
    CHECK(has(out, "when the server next runs"));
    CHECK(db_value(db, "SELECT reset_char FROM globals") == 7);
}

TEST_CASE("cli: bash completion script")
{
    std::string out, err;

    CHECK(run_cli({"completion", "bash"}, &out) == 0);
    CHECK(has(out, "complete -F _merc_server merc-server"));
    CHECK(has(out, "serve) opts=\" --log-file --port --allow-dirty --restore-if-dirty\""));
    CHECK(has(out, "stop) opts=\" now cancel\""));
    CHECK(run_cli({"completion", "zsh"}, nullptr, &err) == 2);
}

TEST_CASE("cli: with a server running, reset-password and respawn are sent to its console")
{
    WorldOnDisk d;

    /* this process stands in for the server: its pid, a server's name */
    char name[16] = {};
    prctl(PR_GET_NAME, name);
    prctl(PR_SET_NAME, "merc-server");
    std::ofstream(d.path / "server.pid") << getpid();

    struct sockaddr_un addr = {};
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "server.sock");
    int listener = socket(AF_UNIX, SOCK_STREAM, 0);
    REQUIRE(bind(listener, (struct sockaddr *)&addr, sizeof(addr)) == 0);
    REQUIRE(listen(listener, 1) == 0);

    for (const auto &[cmd, answer] : {std::pair("reset-password", ONCE_DONE), std::pair("respawn", ONCE_FAILED)}) {
        CAPTURE(cmd);
        std::string line;
        std::thread server([&] {
            int fd = accept(listener, nullptr, nullptr);
            char c;
            while (fd != -1 && recv(fd, &c, 1, 0) == 1 && c != '\n') {
                line += c;
            }
            send(fd, &answer, 1, 0);
            close(fd);
        });
        CHECK(run_cli({"--data-dir", d.path.string(), cmd, "Ann"}) == (answer == ONCE_DONE ? 0 : 1));
        server.join();
        CHECK(line == std::string("@once ") + cmd + " Ann");
    }
    close(listener);
    prctl(PR_SET_NAME, name);
}
