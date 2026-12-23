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
 * The globals and the ban list as tables of world.db (globals_db.h).
 */
#include "testutil.h"

#include <cstring>
#include <random>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/globals_db.h"
#include "core/server.h"
#include "fixture.h"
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

TEST_CASE("globals: every field survives, the dirty bit too")
{
    BlankWorld w;
    TestDb t;
    EncodedTable globals = globals_table();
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
    REQUIRE(globals.load_all(t.db, &n) == 1);
    std::string want, got; /* the padding between fields is not stored */
    global_stored_bytes(g, want);
    global_stored_bytes(*world.globals.data(), got);
    CHECK(got == want);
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
    EncodedTable bans = bans_table(list);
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
