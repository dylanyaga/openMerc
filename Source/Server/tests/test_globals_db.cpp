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
#include "game/session/ban_list.h"
#include "app/game.h"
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
    BanList list;
    BansTable bans(list);
    size_t n = 0;

    list.set(0, "Ishtar", "Spammer", 0x0100007f);
    list.set(2, "", "Other", 0x0200000a); /* 1 stays free, like a deleted entry */
    REQUIRE(list.size() == 3);
    REQUIRE(bans.save_all(t.db));
    {
        Stmt st(t.db, "SELECT count(*), max(pos) FROM bans");
        REQUIRE(st.step());
        CHECK(st.integer(0) == 2);
        CHECK(st.integer(1) == 2);
    }
    list.clear();
    REQUIRE(bans.load_all(t.db, &n) == 1);
    CHECK(n == 2);
    CHECK(list.size() == 3);
    CHECK(std::string(list.at(0).creator) == "Ishtar");
    CHECK(list.at(0).addr == 0x0100007fu);
    CHECK(list.at(1).addr == 0u);
    CHECK(std::string(list.at(2).victim) == "Other");

    list.unban(0);
    REQUIRE(write_diff(t.db, bans, &n));
    CHECK(n == 1);
    REQUIRE(write_diff(t.db, bans, &n));
    CHECK(n == 0);
    list.clear();
    REQUIRE(bans.load_all(t.db, &n) == 1);
    CHECK(n == 1);
    CHECK(std::string(list.at(2).victim) == "Other");

    /* no bans: an empty table, which loads as "empty" */
    list.clear();
    REQUIRE(bans.save_all(t.db));
    list.set(5, "", "", 1);
    CHECK(bans.load_all(t.db, &n) == 0);
    CHECK(list.size() == 0);
    CHECK(list.at(5).addr == 0u);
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
        std::string list(sizeof(int) + MAXBAN * sizeof(struct ban), '\0');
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
        CHECK(game().bans.size() == 1);
        storage().close();
        game().bans.clear();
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
