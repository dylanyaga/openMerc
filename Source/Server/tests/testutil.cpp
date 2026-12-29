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
 * Unit test helpers and the test runner's main().
 */
#define DOCTEST_CONFIG_IMPLEMENT
#include "testutil.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <vector>
#include <unistd.h>

#include "new_db.h"
#include "storage/db/db_schema.h"
#include "storage/db/world_db.h"
#include "app/game.h"

World &world = the_game.world;
#include "storage/storage.h"
#include "app/game.h"
#include "app/app.h"
#include "core/server.h"
#include "app/cli.h"
#include "app/app.h"
#include "core/world.h"

fs::path source_dir(void)
{
    return MERC_SOURCE_DIR;
}

TempDir::TempDir()
{
    const char *base = getenv("TMPDIR");
    std::string tmpl = std::string(base && *base ? base : "/tmp") + "/merc-test-XXXXXX";
    std::vector<char> buf(tmpl.begin(), tmpl.end());

    buf.push_back(0);
    if (!mkdtemp(buf.data())) {
        perror("mkdtemp"); /* also used outside test cases: no REQUIRE */
        abort();
    }
    path = buf.data();
}

TempDir::~TempDir()
{
    std::error_code ec;

    fs::remove_all(path, ec);
}

Cwd::Cwd(const fs::path &p)
{
    old = fs::current_path();
    fs::current_path(p);
}

Cwd::~Cwd()
{
    std::error_code ec;

    fs::current_path(old, ec);
}

fs::path test_world_db(void)
{
    if (const char *shaken = getenv("MERC_TEST_WORLD"); shaken && *shaken) { /* tests/content_shake.py */
        return shaken;
    }
    return source_dir() / ".obj" / "testworld" / "world.db";
}

void copy_world(const fs::path &dir)
{
    fs::path src = source_dir();

    if (!fs::exists(test_world_db())) {
        fprintf(stderr, "no test world %s: make testworld (make test does)\n", test_world_db().c_str());
        abort();
    }
    for (const char *d : {".save", ".tmp"}) {
        fs::create_directories(dir / d);
    }
    fs::copy_file(test_world_db(), dir / "world.db");
    for (const char *f : {"badnames.txt", "badwords.txt"}) {
        fs::copy_file(src / "data" / f, dir / f);
    }
}

namespace {

/* the test world's seven arrays: kept (225 MB) from the second time a process opens it, so a case that runs alone does
   not pay for the copy */
int worlds_opened = 0;
std::vector<std::vector<char>> world_cache;
Recipes recipes_cache; /* and its recipes, zones and sprites (Game::reset() empties them) */
Zones zones_cache;
SpriteTable sprites_cache;

std::vector<RecordRegion *> world_parts(void)
{
    return {&world.map,     &world.chars,  &world.char_templates, &world.items, &world.item_templates,
            &world.effects, &world.globals};
}

} // namespace

OpenWorld::OpenWorld() : cwd((copy_world(dir.path), dir.path))
{
    REQUIRE(world.create());
    if (world_cache.empty()) {
        Db db;
        std::string msg;
        WorldTables tables = world_tables();

        REQUIRE(db.open("world.db", false));
        REQUIRE(world_db_load(db, tables, msg));
        /* the ground's wet and snow of the test world's run is not part of what tests start from */
        game().wetness.clear();
        game().snow_cover.clear();
        game().weather.clear();
        /* the bytes sent to each player: they grow with any text the test world
           script makes the server send (#help, say, ...), and tests that
           fold whole records would change for nothing they test */
        for (int cn = 0; cn < MAXCHARS; cn++) {
            world.chars[cn].comp_volume = 0;
            world.chars[cn].raw_volume = 0;
        }
        if (++worlds_opened < 2) {
            return;
        }
        for (RecordRegion *r : world_parts()) {
            const char *p = (const char *)r->data_ptr();

            world_cache.emplace_back(p, p + r->bytes());
        }
        recipes_cache = game().recipes;
        zones_cache = game().zones;
        sprites_cache = game().sprites;
    } else {
        size_t n = 0;

        game().recipes = recipes_cache;
        game().zones = zones_cache;
        game().sprites = sprites_cache;

        for (RecordRegion *r : world_parts()) {
            memcpy(r->data_ptr(), world_cache[n++].data(), r->bytes());
        }
    }
}

OpenWorld::~OpenWorld()
{
    world.close();
}

static std::string capture_fd(int fd, FILE *stream, const std::function<void()> &f)
{
    char name[] = "/tmp/merc-test-out-XXXXXX";
    int tmp = mkstemp(name), saved;
    std::string text;

    if (tmp == -1) {
        perror("mkstemp");
        abort();
    }
    fflush(stream);
    saved = dup(fd);
    dup2(tmp, fd);
    f();
    fflush(stream);
    dup2(saved, fd);
    close(saved);
    text = read_file(name);
    close(tmp);
    unlink(name);
    return text;
}

std::string capture_stdout(const std::function<void()> &f)
{
    return capture_fd(1, stdout, f);
}

std::string capture_stderr(const std::function<void()> &f)
{
    return capture_fd(2, stderr, f);
}

std::string logged(const std::function<void()> &f)
{
    static std::string lines;

    lines.clear();
    app().log.set_listener([](const char *line, bool, LogEcho) { lines += std::string(line) + "\n"; });
    std::string err = capture_stderr(f);
    app().log.set_listener(nullptr);
    return lines + err;
}

namespace {

/* an empty database with every table: made once and kept beside the test program, for 29 migrations take longer than most
   cases. One older than the program is made again; cases side by side may each make it, the last one stays. */
fs::path empty_db(void)
{
    const fs::path program = fs::read_symlink("/proc/self/exe");
    const fs::path kept = program.parent_path() / "empty.db";
    const fs::path fresh = program.parent_path() / ("empty.db." + std::to_string(getpid()));
    std::error_code none;
    const auto made = fs::last_write_time(kept, none);

    if (!none && made > fs::last_write_time(program)) {
        return kept;
    }
    {
        Db db;
        std::string msg;

        REQUIRE(db.open(fresh.c_str(), true));
        REQUIRE(db_migrate(db, msg));
    }
    fs::rename(fresh, kept);
    return kept;
}

} // namespace

void open_new_db(Db &db, const fs::path &path)
{
    fs::copy_file(empty_db(), path);
    REQUIRE(db.open(path.c_str(), false));
}

TestDb::TestDb()
{
    open_new_db(db, "test.db");
}

void make_world_db(void)
{
    Db db;
    std::string msg;
    WorldTables tables = world_tables();

    if (fs::exists("world.db")) {
        REQUIRE(db.open("world.db", false));
        REQUIRE(db_migrate(db, msg));
    } else {
        open_new_db(db, "world.db");
    }
    REQUIRE(world_db_save_all(db, tables, msg));
}

int run_cli(const std::vector<std::string> &args, std::string *out, std::string *err)
{
    std::vector<std::string> argv_s = {"merc-server"};
    std::vector<char *> argv;
    int ret = 0;
    std::string o, e;

    argv_s.insert(argv_s.end(), args.begin(), args.end());
    for (std::string &a : argv_s) {
        argv.push_back(&a[0]);
    }
    argv.push_back(nullptr);

    /* the command line may chdir (--data-dir): put the directory back */
    Cwd keep(fs::current_path());
    e = capture_stderr([&] { o = capture_stdout([&] { ret = cli_main((int)argv_s.size(), argv.data()); }); });
    if (out) {
        *out = o;
    }
    if (err) {
        *err = e;
    }
    return ret;
}

std::string read_file(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;

    ss << f.rdbuf();
    return ss.str();
}

void write_file(const fs::path &p, const std::string &text)
{
    std::ofstream f(p, std::ios::binary | std::ios::trunc);

    f << text;
}

/* the server's log goes to a file, not into the test output */
static std::string test_log;

void start_fresh(void)
{
    if (world.is_open()) {
        world.close();
    }
    storage_override(nullptr);
    Game::reset();
    App::reset();
    app().log.open(test_log.c_str(), false);
    srandom(1);
    std::signal(SIGCHLD, SIG_DFL); /* a server's start ignores it, and then no child can be waited for */
}

/* Every test case starts from the state of a fresh process: a new Game and
   App (the log back on the test log), no world open, the real clock, the
   storage selected by server.conf and random() as unseeded. So a case
   passes the same alone (make test), in file order and in any order. */
struct FreshState : doctest::IReporter {
    explicit FreshState(const doctest::ContextOptions &)
    {}
    void test_case_start(const doctest::TestCaseData &) override
    {
        start_fresh();
    }
    void report_query(const doctest::QueryData &) override
    {}
    void test_run_start() override
    {}
    void test_run_end(const doctest::TestRunStats &) override
    {}
    void test_case_reenter(const doctest::TestCaseData &) override
    {}
    void test_case_end(const doctest::CurrentTestCaseStats &) override
    {}
    void test_case_exception(const doctest::TestCaseException &) override
    {}
    void subcase_start(const doctest::SubcaseSignature &) override
    {}
    void subcase_end() override
    {}
    void log_assert(const doctest::AssertData &) override
    {}
    void log_message(const doctest::MessageData &) override
    {}
    void test_case_skipped(const doctest::TestCaseData &) override
    {}
};
REGISTER_LISTENER("fresh-state", 1, FreshState);

int main(int argc, char **argv)
{
    doctest::Context context;
    static TempDir logdir;

    test_log = (logdir.path / "test.log").string();
    app().log.open(test_log.c_str(), false);

    context.applyCommandLine(argc, argv);
    return context.run();
}

bool drop_decor_columns(Db &db)
{
    return db.exec("ALTER TABLE map_chunks DROP COLUMN decor; ALTER TABLE map_chunks DROP COLUMN decor_x;"
                   "ALTER TABLE map_chunks DROP COLUMN decor_y; ALTER TABLE map_chunks DROP COLUMN item_x;"
                   "ALTER TABLE map_chunks DROP COLUMN item_y;");
}

bool drop_newest(Db &db)
{
    return db.exec("ALTER TABLE items DROP COLUMN light_colour;"
                   "ALTER TABLE item_templates DROP COLUMN light_colour;" /* 36 */
                   "DROP TABLE sprites;"                                  /* 37 */
                   "ALTER TABLE characters DROP COLUMN walking;"
                   "ALTER TABLE char_templates DROP COLUMN walking;" /* 38 */);
}

bool passwords_in_clear(Db &db)
{
    return drop_newest(db) && db.exec("DROP TABLE knowledge; DROP TABLE game_tables;" /* schemas 32 and 35 */
                                      "ALTER TABLE characters DROP COLUMN passwd_hash;"
                                      "ALTER TABLE char_templates DROP COLUMN passwd_hash;"
                                      "ALTER TABLE characters ADD COLUMN passwd TEXT NOT NULL DEFAULT '';"
                                      "ALTER TABLE char_templates ADD COLUMN passwd TEXT NOT NULL DEFAULT '';");
}

bool drop_own_columns(Db &db)
{
    return passwords_in_clear(db) &&
           db.exec("DROP TABLE quests; DROP TABLE player_quests;" /* schema 28 */
                   "ALTER TABLE items DROP COLUMN own; ALTER TABLE item_templates DROP COLUMN own;"
                   "ALTER TABLE characters DROP COLUMN own; ALTER TABLE char_templates DROP COLUMN own;");
}

bool add_dropped_columns(Db &db)
{
    for (const char *column :
         {"players_created", "npcs_created", "players_died", "npcs_died", "expire_cnt", "expire_run", "gc_cnt",
          "gc_run", "lost_cnt", "lost_run", "body", "transfer_reset_time"}) {
        if (!db.exec((std::string("ALTER TABLE globals ADD COLUMN ") + column + " INTEGER NOT NULL DEFAULT 0")
                             .c_str())) {
            return false;
        }
    }
    for (const char *column : {"online_per_hour", "uptime_per_hour", "max_online_per_hour"}) {
        if (!db.exec((std::string("ALTER TABLE globals ADD COLUMN ") + column + " TEXT NOT NULL DEFAULT '[]'")
                             .c_str())) {
            return false;
        }
    }
    for (const char *table : {"characters", "items", "char_templates", "item_templates"}) {
        const bool has_passwd = table[0] == 'c'; /* characters, char_templates */

        for (const char *column : {"name", "reference", "description", "passwd"}) {
            if (column[0] == 'p' && !has_passwd) {
                continue;
            }
            if (!db.exec((std::string("ALTER TABLE ") + table + " ADD COLUMN " + column + "_tail BLOB").c_str())) {
                return false;
            }
        }
        const bool character = table[0] == 'c';

        for (const char *column : character ? std::vector<const char *>{"future1", "future2", "future3"}
                                            : std::vector<const char *>{"future", "future3"}) {
            if (!db.exec((std::string("ALTER TABLE ") + table + " ADD COLUMN " + column + " TEXT NOT NULL DEFAULT '[]'")
                                 .c_str())) {
                return false;
            }
        }
        if (character &&
            !db.exec((std::string("ALTER TABLE ") + table + " ADD COLUMN unused INTEGER NOT NULL DEFAULT 0").c_str())) {
            return false;
        }
        if (character &&
            (!db.exec((std::string("ALTER TABLE ") + table + " ADD COLUMN data TEXT NOT NULL DEFAULT '[]'").c_str()) ||
             !db.exec((std::string("ALTER TABLE ") + table + " ADD COLUMN text_slots BLOB NOT NULL DEFAULT x''")
                              .c_str()))) {
            return false;
        }
    }
    return true;
}
