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
 * Unit test helpers (make test). Include this first: it pulls in the
 * standard headers before server.h (gendefs.h defines min/max macros).
 */
#ifndef OPENMERC_TESTUTIL_H
#define OPENMERC_TESTUTIL_H

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "doctest.h"

/* the tests reach records directly as world.chars[cn] etc.: their own name
   for game().world (game code uses the handles and globals()) */
class World;
extern World &world;

namespace fs = std::filesystem;

/* the game records are packed: doctest's CHECK binds a reference to its left
   side, which a packed field can't give, so checks copy them first: v(world.chars[n].x) */
template <typename T> T v(T x)
{
    return x;
}

/* the Source/Server directory (content/, data/badnames.txt, ...) */
fs::path source_dir(void);

/* the world the tests start from (make testworld: the fresh world after
   tests/world/testworld.sim, .obj/testworld/world.db) */
fs::path test_world_db(void);

/* a fresh directory under $TMPDIR, removed with everything in it */
struct TempDir {
    fs::path path;

    TempDir();
    ~TempDir();
    TempDir(const TempDir &) = delete;
    TempDir &operator=(const TempDir &) = delete;
};

/* chdir for the lifetime of the object */
struct Cwd {
    fs::path old;

    explicit Cwd(const fs::path &p);
    ~Cwd();
};

/* a copy of the test world in <dir> (world.db, .save, .tmp, badnames/words) */
void copy_world(const fs::path &dir);

/* a private copy of the test world as the current directory, and the World
   in memory loaded from it (without a Storage: nothing is saved unless a
   test does it); closed and deleted afterwards */
class Db;

/* a database at the latest schema taken back to before the columns of schemas 18, 19 and 20 were dropped (the _tail
   columns of the texts, the unused and future columns, the globals nothing read): they are there again, empty */
bool add_dropped_columns(Db &db);

struct OpenWorld {
    TempDir dir;
    Cwd cwd;

    OpenWorld();
    ~OpenWorld();
};

/* the first NPC in the World (the test world has players from 1 on) */
int first_npc(void);

/* what f() wrote to stdout / stderr */
std::string capture_stdout(const std::function<void()> &f);
std::string capture_stderr(const std::function<void()> &f);

/* the log lines f() wrote, wherever an earlier test left the log */
std::string logged(const std::function<void()> &f);

/* the log (app().log) on <file> for a test, then back on the test
   runner's log (test_config_log.cpp) */
struct LogTo {
    std::string file;

    explicit LogTo(const fs::path &p);
    ~LogTo();
};

/* the world in memory as a new world.db in the current directory */
void make_world_db(void);

/* run merc-server's command line in-process; returns the exit status */
int run_cli(const std::vector<std::string> &args, std::string *out = nullptr, std::string *err = nullptr);

/* contents of a file */
std::string read_file(const fs::path &p);
void write_file(const fs::path &p, const std::string &text);

/* A character's int fields by the slot of data[] they came from (core/char_layout.h): the tests that poke whole
   ranges of the old slots keep working on the fields. `kind` is 'p' for a player (every character's and the
   player's fields), 'n' for an NPC (every character's, its settings and its state), 'a' for all of them; a slot no
   field has reads 0 and takes nothing. */
int get_old_slot(struct character &c, char kind, int slot); /* 0 for a slot no field has */
/* an NPC's speech text by its old text slot 0..9 (kill, enemy, greeting, death, guard shout, rescue, keyword, reply, warning, and the bytes of the graves list) */
char *npc_text(struct character &c, int slot);
void set_old_slot(struct character &c, char kind, int slot, int value); /* nothing for a slot no field has */

#endif
