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
 * The SQLite layer (db.h) and world.db's migrations (db_schema.h).
 */
#include "testutil.h"

#include <cstring>

#include "new_db.h"
#include "storage/db/db_schema.h"
#include "storage/db/encoded_table.h"
#include "core/server.h"

TEST_CASE("db: open, statements, transactions")
{
    TempDir d;
    std::string path = (d.path / "t.db").string();
    Db db;

    /* errors are logged (the test runner's log file) and kept in error() */
    CHECK_FALSE(db.open(path.c_str(), false));
    CHECK(db.error().find("open") != std::string::npos);
    CHECK_FALSE(fs::exists(path));

    REQUIRE(db.open(path.c_str(), true));
    {
        Stmt st(db, "PRAGMA journal_mode");
        REQUIRE(st.step());
        CHECK(st.text(0) == "wal");
    }
    REQUIRE(db.exec("CREATE TABLE t (id INTEGER PRIMARY KEY, name TEXT, data BLOB) STRICT"));

    Stmt ins(db, "INSERT INTO t (name, data) VALUES (?, ?)");
    const unsigned char blob[3] = {0, 0xff, 7};
    CHECK(ins.bind(1, "first").bind_blob(2, blob, 3).run());
    CHECK(db.last_insert_id() == 1);
    ins.reset();
    CHECK(ins.bind(1, nullptr).bind_null(2).run());

    Stmt sel(db, "SELECT id, name, data FROM t ORDER BY id");
    REQUIRE(sel.step());
    CHECK(sel.int64(0) == 1);
    CHECK(sel.text(1) == "first");
    REQUIRE(sel.bytes(2) == 3);
    CHECK(memcmp(sel.blob(2), blob, 3) == 0);
    REQUIRE(sel.step());
    CHECK(sel.is_null(1));
    CHECK_FALSE(sel.step());
    CHECK_FALSE(sel.failed());

    {
        Transaction tx(db);
        REQUIRE(tx.ok());
        CHECK(db.exec("DELETE FROM t"));
        /* no commit: rolled back */
    }
    {
        Stmt n(db, "SELECT count(*) FROM t");
        REQUIRE(n.step());
        CHECK(n.integer(0) == 2);
    }
    {
        Transaction tx(db);
        CHECK(db.exec("DELETE FROM t WHERE id=1"));
        CHECK(tx.commit());
    }
    {
        Stmt n(db, "SELECT count(*) FROM t");
        REQUIRE(n.step());
        CHECK(n.integer(0) == 1);
    }

    {
        Stmt bad(db, "SELECT nonsense FROM nowhere");
        CHECK_FALSE(bad.ok());
        CHECK_FALSE(bad.step());
        CHECK(bad.failed());
    }
    CHECK(db.error().find("no such table") != std::string::npos);
    {
        Stmt dup(db, "INSERT INTO t (id) VALUES (2)");
        CHECK_FALSE(dup.run());
    }
    CHECK(db.error().find("UNIQUE") != std::string::npos);
}

TEST_CASE("db: migrations bring a new database to the current version, once")
{
    TempDir d;
    const auto folder = d.path / std::string(200, 'x'); /* what is said has room for a long path */
    std::string path = (folder / "world.db").string();
    std::string msg;
    Db db;

    std::filesystem::create_directory(folder);
    REQUIRE(db.open(path.c_str(), true));
    CHECK(db.user_version() == 0);
    REQUIRE(db_migrate(db, msg));
    CHECK(msg.find("from schema version 0 to") != std::string::npos);
    CHECK(db.user_version() == db_schema_version());
    {
        Stmt st(db, "SELECT value FROM meta WHERE key='created'");
        REQUIRE(st.step());
        CHECK(st.text(0).size() == 20); /* 2026-11-22T12:00:00Z */
        Stmt admin(db, "SELECT count(*) FROM sqlite_master WHERE name IN ('admin_users', 'audit_log')");
        REQUIRE(admin.step());
        CHECK(admin.integer(0) == 0); /* made by an old step, gone with a later one */
    }

    REQUIRE(db_migrate(db, msg));
    CHECK(msg.find("up to date") != std::string::npos);

    /* a database from a newer merc-server is refused, untouched */
    REQUIRE(db.set_user_version(db_schema_version() + 1));
    CHECK_FALSE(db_migrate(db, msg));
    CHECK(msg.find("knows only up to " + std::to_string(db_schema_version())) != std::string::npos);
    CHECK(db.user_version() == db_schema_version() + 1);
}

TEST_CASE("db: a world from before the dropped columns loses them: the text leftovers, the future fields, the dead "
          "globals")
{
    TempDir d;
    Db db;
    std::string msg;

    REQUIRE(db.open((d.path / "world.db").string().c_str(), true));
    REQUIRE(db_migrate(db, msg));
    REQUIRE(add_dropped_columns(db));
    REQUIRE(db.exec("ALTER TABLE zones DROP COLUMN indoors")); /* schema 23 */
    REQUIRE(drop_decor_columns(db));                           /* schema 25 */
    REQUIRE(drop_own_columns(db));                             /* schema 27, 26 */
    REQUIRE(db.set_user_version(
            17)); /* before the _tail columns (18), the future fields (19) and the dead globals (20) went */

    REQUIRE(db_migrate(db, msg));
    CHECK(db.user_version() == db_schema_version());
    for (const char *table : {"characters", "items", "char_templates", "item_templates"}) {
        Stmt cols(db, (std::string("SELECT count(*) FROM pragma_table_info('") + table +
                       "') WHERE name LIKE '%!_tail' ESCAPE '!'")
                              .c_str());

        REQUIRE(cols.step());
        CHECK(cols.integer(0) == 0);
        Stmt fut(db, (std::string("SELECT count(*) FROM pragma_table_info('") + table +
                      "') WHERE name LIKE 'future%' OR name = 'unused'")
                             .c_str());

        REQUIRE(fut.step());
        CHECK(fut.integer(0) == 0);
    }
    Stmt dead(db, "SELECT count(*) FROM pragma_table_info('globals') WHERE name IN ('body', 'transfer_reset_time', "
                  "'online_per_hour', 'players_created')");

    REQUIRE(dead.step());
    CHECK(dead.integer(0) == 0);
}

/* one row of zeros and empty texts */
static void add_blank_row(Db &db, const char *table)
{
    std::string names, values;
    {
        Stmt cols(db, (std::string("SELECT name, type FROM pragma_table_info('") + table + "')").c_str());

        while (cols.step()) {
            names += (names.empty() ? "\"" : ",\"") + cols.text(0) + "\"";
            values += std::string(values.empty() ? "" : ",") + (cols.text(1) == "TEXT"   ? "''"
                                                                : cols.text(1) == "BLOB" ? "X''"
                                                                                         : "0");
        }
    }
    REQUIRE(db.exec((std::string("INSERT INTO ") + table + " (" + names + ") VALUES (" + values + ")").c_str()));
}

TEST_CASE("db: a world from before the stats had five parts loses the unused fifth of every stat")
{
    TempDir d;
    Db db;
    std::string msg;

    REQUIRE(db.open((d.path / "world.db").string().c_str(), true));
    REQUIRE(db_migrate(db, msg));
    for (const char *table : {"characters", "char_templates"}) {
        add_blank_row(db, table); /* then the old six-part stats */
        REQUIRE(db.exec((std::string("UPDATE ") + table +
                         " SET attrib = '[[1,2,3,4,0,5],[6,7,8,9,0,10]]', hp = '[11,12,13,14,0,15]',"
                         " endurance = '[16,17,18,19,0,20]', mana = '[21,22,23,24,0,25]',"
                         " skill = '[[26,27,28,29,0,30]]'")
                                .c_str()));
    }
    REQUIRE(db.exec("ALTER TABLE zones DROP COLUMN indoors")); /* schema 23 */
    REQUIRE(drop_decor_columns(db));                           /* schema 25 */
    REQUIRE(drop_own_columns(db));                             /* schema 27, 26 */
    REQUIRE(db.set_user_version(20));
    REQUIRE(db_migrate(db, msg));
    CHECK(db.user_version() == db_schema_version());
    for (const char *table : {"characters", "char_templates"}) {
        Stmt st(db, (std::string("SELECT attrib, hp, endurance, mana, skill FROM ") + table).c_str());

        REQUIRE(st.step());
        CHECK(st.text(0) == "[[1,2,3,4,5],[6,7,8,9,10]]");
        CHECK(st.text(1) == "[11,12,13,14,15]");
        CHECK(st.text(2) == "[16,17,18,19,20]");
        CHECK(st.text(3) == "[21,22,23,24,25]");
        CHECK(st.text(4) == "[[26,27,28,29,30]]");
    }
}

TEST_CASE("db: what an NPC taught for an item goes, and nothing else of it")
{
    TempDir d;
    Db db;
    std::string msg;

    REQUIRE(db.open((d.path / "world.db").string().c_str(), true));
    REQUIRE(db_migrate(db, msg));
    for (const char *table : {"characters", "char_templates"}) {
        add_blank_row(db, table);
        REQUIRE(db.exec((std::string("ALTER TABLE ") + table +
                         " ADD COLUMN npc_teach_skill INTEGER NOT NULL DEFAULT 19;" + "ALTER TABLE " + table +
                         " ADD COLUMN npc_teach_exp INTEGER NOT NULL DEFAULT 618;" + "ALTER TABLE " + table +
                         " ADD COLUMN npc_special_command TEXT NOT NULL DEFAULT '#stunspec';" + "UPDATE " + table +
                         " SET npc_want_item = 216, npc_say_greeting = 'Hello, %s.'")
                                .c_str()));
    }
    REQUIRE(passwords_in_clear(db)); /* schema 30 */
    REQUIRE(db.set_user_version(28));
    REQUIRE(db_migrate(db, msg));
    CHECK(db.user_version() == db_schema_version());
    for (const char *table : {"characters", "char_templates"}) {
        INFO(std::string(table));
        Stmt gone(db, (std::string("SELECT count(*) FROM pragma_table_info('") + table +
                       "') WHERE name LIKE 'npc_teach%' OR name = 'npc_special_command'")
                              .c_str());
        Stmt kept(db, (std::string("SELECT npc_want_item, npc_say_greeting FROM ") + table).c_str());

        REQUIRE(gone.step());
        CHECK(gone.integer(0) == 0);
        REQUIRE(kept.step());
        CHECK(kept.integer(0) == 216);
        CHECK(kept.text(1) == "Hello, %s.");
    }
}

TEST_CASE("db: a password kept in clear goes, and its character is no longer asked for one")
{
    TempDir d;
    Db db;
    std::string msg;

    REQUIRE(db.open((d.path / "world.db").string().c_str(), true));
    REQUIRE(db_migrate(db, msg));
    add_blank_row(db, "characters");
    REQUIRE(passwords_in_clear(db)); /* schema 30 */
    REQUIRE(db.exec(("UPDATE characters SET passwd = 'swordfish', flags = " +
                     std::to_string((unsigned long long)(CF_PASSWD | CF_PLAYER)))
                            .c_str()));
    REQUIRE(db.set_user_version(29));
    REQUIRE(db_migrate(db, msg));

    Stmt st(db, "SELECT flags, passwd_hash FROM characters");
    REQUIRE(st.step());
    CHECK((unsigned long long)st.int64(0) == (unsigned long long)CF_PLAYER);
    CHECK(st.text(1) == "");
    Stmt gone(db, "SELECT count(*) FROM pragma_table_info('characters') WHERE name = 'passwd'");
    REQUIRE(gone.step());
    CHECK(gone.integer(0) == 0);
}

TEST_CASE("db: the fields nobody read go, and what stands beside them stays")
{
    TempDir d;
    Db db;
    std::string msg;

    REQUIRE(db.open((d.path / "world.db").string().c_str(), true));
    REQUIRE(db_migrate(db, msg));
    add_blank_row(db, "characters");
    add_blank_row(db, "item_templates");
    REQUIRE(db.exec("DROP TABLE knowledge; DROP TABLE game_tables;" /* schemas 32 and 35 */
                    "ALTER TABLE characters ADD COLUMN player_arena_fight INTEGER NOT NULL DEFAULT 1;"
                    "ALTER TABLE item_templates ADD COLUMN t_bought INTEGER NOT NULL DEFAULT 3;"
                    "ALTER TABLE item_templates ADD COLUMN t_sold INTEGER NOT NULL DEFAULT 4;"
                    "UPDATE characters SET player_arena_monster = 5; UPDATE item_templates SET value = 70;"));
    REQUIRE(drop_newest(db));
    REQUIRE(db.set_user_version(30));
    REQUIRE(db_migrate(db, msg));
    CHECK(db.user_version() == db_schema_version());

    Stmt gone(db, "SELECT (SELECT count(*) FROM pragma_table_info('characters') WHERE name = 'player_arena_fight') + "
                  "(SELECT count(*) FROM pragma_table_info('item_templates') WHERE name IN ('t_bought', 't_sold'))");
    REQUIRE(gone.step());
    CHECK(gone.integer(0) == 0);
    Stmt kept(db, "SELECT (SELECT player_arena_monster FROM characters), (SELECT value FROM item_templates)");
    REQUIRE(kept.step());
    CHECK(kept.integer(0) == 5);
    CHECK(kept.integer(1) == 70);
}

TEST_CASE("db: who had the alignment of a shopkeeper gets the flag, and keeps the ones there were")
{
    TempDir d;
    Db db;
    std::string msg;

    REQUIRE(db.open((d.path / "world.db").string().c_str(), true));
    REQUIRE(db_migrate(db, msg));
    add_blank_row(db, "char_templates");
    for (const auto &[alignment, flags] :
         {std::pair<const char *, unsigned long long>{"10000", CF_INNOCENT | CF_MERCHANT}, {"9999", CF_MERCHANT}}) {
        INFO(alignment);
        REQUIRE(db.exec(("UPDATE char_templates SET alignment = " + std::string(alignment) +
                         ", flags = " + std::to_string(CF_MERCHANT))
                                .c_str()));
        REQUIRE(db.exec("DROP TABLE game_tables;" /* schema 35 */));
        REQUIRE(drop_newest(db));
        REQUIRE(db.set_user_version(32));
        REQUIRE(db_migrate(db, msg));
        Stmt st(db, "SELECT flags FROM char_templates");

        REQUIRE(st.step());
        CHECK((unsigned long long)st.int64(0) == flags);
    }
}

TEST_CASE("db: a world from before the respawn time gets it: none of its own")
{
    TempDir d;
    Db db;
    std::string msg;

    REQUIRE(db.open((d.path / "world.db").string().c_str(), true));
    REQUIRE(db_migrate(db, msg));
    add_blank_row(db, "characters");
    REQUIRE(db.exec("DROP TABLE game_tables;" /* schema 35 */
                    "ALTER TABLE characters DROP COLUMN npc_respawn_minutes;"
                    "ALTER TABLE char_templates DROP COLUMN npc_respawn_minutes"));
    REQUIRE(drop_newest(db));
    REQUIRE(db.set_user_version(33));
    REQUIRE(db_migrate(db, msg));
    Stmt st(db, "SELECT npc_respawn_minutes FROM characters");

    REQUIRE(st.step());
    CHECK(st.integer(0) == 0);
}

TEST_CASE("db: who was walking when x 0 still meant nowhere goes on, and who was not has no place left over")
{
    TempDir d;
    Db db;
    std::string msg;

    REQUIRE(db.open((d.path / "world.db").string().c_str(), true));
    REQUIRE(db_migrate(db, msg));
    for (const std::string table : {"characters", "char_templates"}) {
        add_blank_row(db, table.c_str());
        for (const auto &[before, after] : {std::pair<const char *, const char *>{"29,44", "1:29,44"},
                                            {"29,0", "1:29,0"},
                                            {"0,44", "0:0,0"},
                                            {"0,0", "0:0,0"}}) {
            INFO(table, " ", before);
            REQUIRE(db.exec(("UPDATE " + table + " SET (goto_x, goto_y) = (" + before + ");" +
                             "ALTER TABLE characters DROP COLUMN walking;"
                             "ALTER TABLE char_templates DROP COLUMN walking;")
                                    .c_str()));
            REQUIRE(db.set_user_version(37));
            REQUIRE(db_migrate(db, msg));
            Stmt st(db, ("SELECT walking || ':' || goto_x || ',' || goto_y FROM " + table).c_str());

            REQUIRE(st.step());
            CHECK(st.text(0) == after);
        }
    }
}

TEST_CASE("db: in a world from before the fields a greeting stays one, and a word for the server does not become one")
{
    for (const auto &[slot, greeting] :
         {std::pair<std::string, std::string>{"Hello, %s.", "Hello, %s."}, {"#stunspec", ""}, {"#cursespec", ""}}) {
        INFO(slot);
        TempDir d;
        Db db;
        std::string msg;

        open_new_db(db, d.path / "world.db");
        for (const char *table : {"characters", "char_templates"}) {
            REQUIRE(db.exec((std::string("ALTER TABLE ") + table + " ADD COLUMN data TEXT NOT NULL DEFAULT '[]';" +
                             "ALTER TABLE " + table + " ADD COLUMN text_slots BLOB NOT NULL DEFAULT x''")
                                    .c_str()));
        }
        add_blank_row(db, "char_templates");
        /* ten texts of 160 bytes, the greeting is the third */
        REQUIRE(db.exec(("UPDATE char_templates SET data = '[0]', text_slots = CAST(zeroblob(320) || CAST('" + slot +
                         "' AS BLOB) || zeroblob(" + std::to_string(1280 - slot.size()) + ") AS BLOB)")
                                .c_str()));
        REQUIRE(db.exec("ALTER TABLE zones DROP COLUMN indoors")); /* schema 23 */
        REQUIRE(drop_decor_columns(db));                           /* schema 25 */
        REQUIRE(drop_own_columns(db));                             /* schema 28 to 26 */
        REQUIRE(db.set_user_version(21));
        REQUIRE(db_migrate(db, msg));

        Stmt st(db, "SELECT npc_say_greeting FROM char_templates");
        REQUIRE(st.step());
        CHECK(st.text(0) == greeting);
    }
}

TEST_CASE("cli: migrate creates world.db in the data directory")
{
    TempDir d;
    std::string out, err;

    fs::create_directory(d.path / ".dat"); /* a (still empty) world */
    CHECK(run_cli({"--data-dir", d.path.string(), "migrate"}, &out, &err) == 0);
    CHECK(out.find("migrated from schema version 0") != std::string::npos);
    CHECK(fs::exists(d.path / "world.db"));
    CHECK(run_cli({"--data-dir", d.path.string(), "migrate"}, &out, &err) == 0);
    CHECK(out.find("up to date") != std::string::npos);
}

TEST_CASE("encoded table: what was written is read back in the same order, and no further than its end")
{
    ByteWriter out;

    out.integer(-7);
    out.text("a door");
    out.text("");
    const std::vector<unsigned char> bytes = out.take();
    ByteReader in(bytes);

    CHECK(in.integer() == -7);
    CHECK(in.text() == "a door");
    CHECK(in.text().empty());
    CHECK_THROWS_AS(in.integer(), std::out_of_range);

    /* a text that claims to be longer than what is there */
    out = ByteWriter();
    out.integer(1000);
    const std::vector<unsigned char> cut = out.take();
    CHECK_THROWS_AS(ByteReader(cut).text(), std::out_of_range);
}
