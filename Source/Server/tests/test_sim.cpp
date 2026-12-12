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
 * The whole engine, in simulate mode (sim.cpp): a scripted player creates a
 * character, walks, talks and leaves; two runs with the same seed must
 * leave identical worlds. Each run is a child process (the game keeps its
 * state in globals).
 */
#include "testutil.h"

#include <sys/wait.h>
#include <unistd.h>

#include "core/server.h"
#include "app/cli.h"

static const char *const script = "0    newlogin\n"
                                  "2    challenge\n"
                                  "40   move 520 512\n"
                                  "90   say hello there\n"
                                  "160  say /who\n"
                                  "300  exit\n";

/* runs the simulation in <dir> in a child process; returns its exit status */
static int simulate_in(const fs::path &dir, long ticks, unsigned int seed)
{
    pid_t pid;
    int status = -1;

    write_file(dir / "test.sim", script);
    fflush(nullptr);
    pid = fork();
    if (pid == 0) {
        int rc;

        if (chdir(dir.c_str())) {
            _exit(99);
        }
        rc = cmd_simulate({.ticks = ticks,
                           .seed = seed,
                           .script = "test.sim",
                           .capture = "capture.bin",
                           .world_out = "image",
                           .log_file = "sim.log"});
        _exit(rc);
    }
    REQUIRE(pid > 0);
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

TEST_CASE("simulate: a scripted session is deterministic")
{
    TempDir a, b;

    copy_world(a.path);
    copy_world(b.path);
    REQUIRE(simulate_in(a.path, 400, 7) == 0);
    REQUIRE(simulate_in(b.path, 400, 7) == 0);

    for (const char *f : {"map.dat", "char.dat", "tchar.dat", "item.dat", "titem.dat", "effect.dat", "global.dat"}) {
        INFO(f);
        CHECK(read_file(a.path / "image" / f) == read_file(b.path / "image" / f));
    }
    /* the player got the game, byte for byte the same both times (packets
	   no longer carry leftover stack bytes) */
    CHECK(fs::file_size(a.path / "capture.bin") > 1000);
    CHECK(read_file(a.path / "capture.bin") == read_file(b.path / "capture.bin"));

    std::string log = read_file(a.path / "sim.log");
    CHECK(log.find("Created new character") != std::string::npos);
    CHECK(log.find("Simulation done") != std::string::npos);
    CHECK(log.find("Says \"hello there\"") != std::string::npos);
}

TEST_CASE("simulate: the world changes, and the shutdown leaves it clean")
{
    TempDir a;
    std::string before;

    copy_world(a.path);
    REQUIRE(simulate_in(a.path, 0, 7) == 0); /* just start and shut down */
    before = read_file(a.path / "image/char.dat");
    REQUIRE(simulate_in(a.path, 400, 7) == 0);
    CHECK(read_file(a.path / "image/char.dat") != before); /* a character was created */

    std::string g = read_file(a.path / "image/global.dat");
    REQUIRE(g.size() == sizeof(struct global));
    CHECK((((const struct global *)g.data())->flags & GF_DIRTY) == 0);
}
