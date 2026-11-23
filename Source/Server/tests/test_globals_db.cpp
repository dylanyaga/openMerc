/*
 * The globals and the ban list as tables of world.db (globals_db.h), and
 * import-dat / export-dat carrying them with the rest of the world.
 */
#include "testutil.h"

#include <cstring>
#include <random>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/globals_db.h"
#include "core/server.h"
#include "storage/db/bans.h"
#include "storage/storage.h"
#include "core/world.h"

namespace {

struct TestDb {
    Db db;

    TestDb()
    {
        std::string msg;

        REQUIRE(db.open("test.db", true)); /* not the copied world.db */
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
    return tx.ok() && t.write(db, c.data(), c.data() + c.size()) && tx.commit();
}

} // namespace

TEST_CASE("globals: every field survives, the dirty bit too; the padding stays")
{
    OpenWorld w;
    TestDb t;
    GlobalsTable globals;
    std::mt19937 rng(99);
    struct global g;
    size_t n = 0;

    CHECK(globals.load_all(t.db, &n) == 0); /* no row yet */
    for (size_t i = 0; i < sizeof(g); i++) {
        ((unsigned char *)&g)[i] = (unsigned char)rng();
    }
    g.flags |= GF_DIRTY;
    *world.globals.data() = g;
    REQUIRE(globals.save_all(t.db));

    memset(world.globals.data(), 0, sizeof(struct global)); /* a new World */
    world.globals->_pad_i386[0] = g._pad_i386[0];           /* (not stored: kept) */
    world.globals->_pad_i386[1] = g._pad_i386[1];
    REQUIRE(globals.load_all(t.db, &n) == 1);
    CHECK(memcmp(world.globals.data(), &g, sizeof(g)) == 0);
    CHECK((world.globals->flags & GF_DIRTY) != 0); /* a crash shows */

    world.globals->ticker++;
    REQUIRE(write_diff(t.db, globals, &n));
    CHECK(n == 1);
    REQUIRE(write_diff(t.db, globals, &n));
    CHECK(n == 0);
    Stmt st(t.db, "SELECT ticker FROM globals");
    REQUIRE(st.step());
    CHECK(st.integer(0) == v(world.globals->ticker));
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
    ban[1].addr = 0; /* deleted */
    snprintf(ban[2].victim, sizeof(ban[2].victim), "Other");
    ban[2].addr = 0x0200000a;
    maxban = 3;
    REQUIRE(bans.save_all(t.db));
    {
        Stmt st(t.db, "SELECT count(*), max(pos) FROM bans");
        REQUIRE(st.step());
        CHECK(st.integer(0) == 2);
        CHECK(st.integer(1) == 2);
    }
    clear_bans();
    REQUIRE(bans.load_all(t.db, &n) == 1);
    CHECK(n == 2);
    CHECK(maxban == 3);
    CHECK(std::string(ban[0].creator) == "Ishtar");
    CHECK(ban[0].addr == 0x0100007fu);
    CHECK(ban[1].addr == 0u);
    CHECK(std::string(ban[2].victim) == "Other");

    ban[0].addr = 0; /* unbanned */
    REQUIRE(write_diff(t.db, bans, &n));
    CHECK(n == 1);
    REQUIRE(write_diff(t.db, bans, &n));
    CHECK(n == 0);
    clear_bans();
    REQUIRE(bans.load_all(t.db, &n) == 1);
    CHECK(n == 1);
    CHECK(std::string(ban[2].victim) == "Other");

    /* no bans: an empty table, which loads as "empty" */
    clear_bans();
    REQUIRE(bans.save_all(t.db));
    ban[5].addr = 1;
    CHECK(bans.load_all(t.db, &n) == 0);
    CHECK(maxban == 0);
    clear_bans();
}

TEST_CASE("import-dat: an old world's .dat files and banlist.dat into world.db, byte for byte")
{
    TempDir d;
    std::string out, err;
    std::vector<std::string> before;
    const char *const files[] = {"char.dat",  "item.dat",   "effect.dat", "tchar.dat",
                                 "titem.dat", "global.dat", "map.dat"};

    /* an old world: the test world as .dat files, global.dat padded to 4 KB
	   like the old repo's, and a ban list */
    {
        OpenWorld w;

        world.globals->flags |= GF_DIRTY; /* left by a crash */
        REQUIRE(world.write_image((d.path / ".dat").c_str()));
        world.globals->flags &= ~GF_DIRTY;
        REQUIRE(world.write_image((d.path / "clean").c_str()));
    }
    write_file(d.path / ".dat/global.dat",
               read_file(d.path / ".dat/global.dat") + std::string(4096 - sizeof(struct global), '\0'));
    for (const char *f : files) {
        before.push_back(read_file(d.path / "clean" / f));
    }
    {
        std::string list(sizeof(int) + sizeof(ban), '\0');
        struct ban b = {};
        int one = 1;

        snprintf(b.victim, sizeof(b.victim), "Banned");
        b.addr = 0x0300000a;
        memcpy(&list[0], &one, sizeof(one));
        memcpy(&list[sizeof(int)], &b, sizeof(b));
        write_file(d.path / "banlist.dat", list);
    }

    CHECK(run_cli({"--data-dir", d.path.string(), "import-dat", "--yes"}, &out, &err) == 0);
    CHECK(out.find("stored in world.db from .dat: ") == 0);
    CHECK(out.find("1 ban list places") != std::string::npos);
    {
        Db db;
        REQUIRE(db.open((d.path / "world.db").c_str(), false));
        Stmt st(db, "SELECT victim FROM bans");
        REQUIRE(st.step());
        CHECK(st.text(0) == "Banned");
    }

    /* the world in the database is the old one (it starts clean) */
    {
        Cwd cwd(d.path);

        REQUIRE(storage().open());
        REQUIRE(world.write_image("after"));
        CHECK(maxban == 1);
        storage().close();
        clear_bans();
    }
    size_t i = 0;
    for (const char *f : files) {
        INFO(f);
        CHECK(read_file(d.path / "after" / f) == before[i++]);
    }

    /* also from another directory (an old .dat checkpoint); short files are refused */
    fs::create_directories(d.path / "short");
    for (const char *f : files) {
        write_file(d.path / "short" / f, "x");
    }
    CHECK(run_cli({"--data-dir", d.path.string(), "import-dat", "--yes", "short"}, &out, &err) == 1);
    CHECK(run_cli({"--data-dir", d.path.string(), "import-dat", "--yes", "clean"}, &out, &err) == 0);
    CHECK(out.find("from clean: ") != std::string::npos);
}
