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
 * The world in world.db: RecordTable (record_db.h; random records of every
 * field survive, diff finds exactly the changes), the whole world through
 * world_db.h byte for byte, and the snapshot writer (snapshot.h: one
 * transaction per batch, failed batches retried with the next).
 */
#include "testutil.h"

#include <cstring>
#include <random>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/record_db.h"
#include "storage/db/record_fields.h"
#include "storage/snapshot.h"
#include "storage/db/world_db.h"
#include "app/game.h"
#include "core/server.h"
#include "fixture.h"
#include "game/effects/effect_kind.h"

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

template <typename T> void randomise(T &rec, std::mt19937 &rng)
{
    for (size_t i = 0; i < sizeof(T); i++) {
        ((unsigned char *)&rec)[i] = (unsigned char)rng();
    }
}

size_t rows(Db &db, const char *table)
{
    Stmt st(db, (std::string("SELECT count(*) FROM ") + table).c_str());

    return st.step() ? (size_t)st.int64(0) : 0;
}

/* small arrays standing in for the world's */
std::vector<struct character> test_chars(6);
std::vector<struct item> test_items(5);
std::vector<struct effect> test_effects(4);
void *chars_base(void)
{
    return test_chars.data();
}
void *items_base(void)
{
    return test_items.data();
}
void *effects_base(void)
{
    return test_effects.data();
}

/* writes every change of <t>'s diff in one transaction */
bool write_diff(Db &db, SlotTable &t, size_t *n)
{
    std::vector<Change> c;
    Transaction tx(db);

    *n = t.diff(c);
    return tx.ok() && t.write(db, c.data(), c.data() + c.size()) && tx.commit();
}

/* n records alike in every stored field (the padding between fields is not stored) */
template <class T> bool same_records(const T *a, const T *b, size_t n, const Field *fs, size_t nf)
{
    for (size_t k = 0; k < n; k++) {
        std::string x, y;

        stored_bytes((const unsigned char *)&a[k], fs, nf, x);
        stored_bytes((const unsigned char *)&b[k], fs, nf, y);
        if (x != y) {
            return false;
        }
    }
    return true;
}

} // namespace

TEST_CASE("RecordTable: random characters, items and effects survive byte for byte")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    std::mt19937 rng(7);
    RecordTable chars("characters", character_fields, character_field_count, sizeof(struct character),
                      test_chars.size(), chars_base);
    RecordTable items("items", item_record_fields, item_record_field_count, sizeof(struct item), test_items.size(),
                      items_base);
    RecordTable effects("effects", effect_record_fields, effect_record_field_count, sizeof(struct effect),
                        test_effects.size(), effects_base);

    for (auto &c : test_chars) {
        randomise(c, rng);
    }
    for (auto &x : test_items) {
        randomise(x, rng);
    }
    for (auto &e : test_effects) {
        randomise(e, rng);
    }
    memset((void *)&test_chars[2], 0, sizeof(struct character)); /* an empty slot: no row */
    std::vector<struct character> c0 = test_chars;
    std::vector<struct item> i0 = test_items;
    std::vector<struct effect> e0 = test_effects;

    REQUIRE(chars.save_all(t.db));
    REQUIRE(items.save_all(t.db));
    REQUIRE(effects.save_all(t.db));
    CHECK(rows(t.db, "characters") == test_chars.size() - 1);

    memset((void *)test_chars.data(), 0x33, test_chars.size() * sizeof(struct character));
    memset(test_items.data(), 0x33, test_items.size() * sizeof(struct item));
    memset(test_effects.data(), 0x33, test_effects.size() * sizeof(struct effect));
    size_t n = 0;
    REQUIRE(chars.load_all(t.db, &n) == 1);
    CHECK(n == test_chars.size() - 1);
    REQUIRE(items.load_all(t.db, nullptr) == 1);
    REQUIRE(effects.load_all(t.db, nullptr) == 1);
    /* every field is in the tables, strings with their leftover bytes */
    CHECK(same_records(test_chars.data(), c0.data(), c0.size(), character_fields, character_field_count));
    CHECK(same_records(test_items.data(), i0.data(), i0.size(), item_record_fields, item_record_field_count));
    CHECK(same_records(test_effects.data(), e0.data(), e0.size(), effect_record_fields, effect_record_field_count));

    /* is_player is computed from the flags */
    test_chars[1].flags = CF_PLAYER;
    REQUIRE(write_diff(t.db, chars, &n));
    CHECK(n == 1);
    Stmt st(t.db, "SELECT is_player, is_body FROM characters WHERE id=1");
    REQUIRE(st.step());
    CHECK(st.integer(0) == 1);
    CHECK(st.integer(1) == 0);
}

TEST_CASE("RecordTable: diff returns exactly what changed, once; emptied records lose their row")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    std::mt19937 rng(9);
    RecordTable items("items", item_record_fields, item_record_field_count, sizeof(struct item), test_items.size(),
                      items_base);
    size_t n = 0;

    for (auto &x : test_items) {
        randomise(x, rng);
    }
    REQUIRE(items.save_all(t.db));
    REQUIRE(write_diff(t.db, items, &n));
    CHECK(n == 0);

    test_items[0].value = 77;
    memset(&test_items[3], 0, sizeof(struct item));
    REQUIRE(write_diff(t.db, items, &n));
    CHECK(n == 2);
    CHECK(rows(t.db, "items") == test_items.size() - 1);
    REQUIRE(write_diff(t.db, items, &n));
    CHECK(n == 0);

    std::vector<struct item> want = test_items;
    REQUIRE(items.load_all(t.db, nullptr) == 1);
    CHECK(same_records(test_items.data(), want.data(), want.size(), item_record_fields, item_record_field_count));

    /* an empty table loads as "empty" and leaves the array alone */
    REQUIRE(t.db.exec("DELETE FROM items"));
    CHECK(items.load_all(t.db, nullptr) == 0);
    CHECK(v(test_items[0].value) == 77u);
}

TEST_CASE("world_db: a world with something of each kind comes back as it was")
{
    BlankWorld w;
    TestDb t;
    WorldTables tables = world_tables();
    std::string msg;
    Character ann = make_player({.name = "Ann"});

    make_npc({.name = "Rat", .x = ARENA_X + 1});
    carry_item(ann, Carried::worn, WN_HEAD);
    make_item({.name = "lamp", .x = ARENA_X, .y = ARENA_Y + 1})->light[0] = 40;
    fx_add_effect(FX_TELEPORTMIST, 12, 34, 56, 0);
    Tile::at(MAPX - 1, MAPY - 1)->sprite = 77;
    Tile::at(3, 4)->flags |= MF_INDOORS;
    globals()->ticker = 4711;

    std::vector<struct character> chars(world.chars.data(), world.chars.data() + MAXCHARS);
    std::vector<struct item> items(world.items.data(), world.items.data() + MAXITEM);
    std::vector<struct effect> effects(world.effects.data(), world.effects.data() + MAXEFFECT);
    std::vector<struct character> tchars(world.char_templates.data(), world.char_templates.data() + MAXTCHARS);
    std::vector<struct item> titems(world.item_templates.data(), world.item_templates.data() + MAXTITEM);
    std::vector<struct map> map(world.map.data(), world.map.data() + (size_t)MAPX * MAPY);
    struct global globs = *world.globals.data();

    REQUIRE(world_db_save_all(t.db, tables, msg));

    memset((void *)world.chars.data(), 0x11, sizeof(struct character) * MAXCHARS);
    memset(world.items.data(), 0x22, sizeof(struct item) * MAXITEM);
    memset(world.effects.data(), 0x33, sizeof(struct effect) * MAXEFFECT);
    memset((void *)world.char_templates.data(), 0x44, sizeof(struct character) * MAXTCHARS);
    memset(world.item_templates.data(), 0x55, sizeof(struct item) * MAXTITEM);
    memset(world.map.data(), 0x66, MAPSIZE);
    world.globals->ticker = -1;

    WorldTables again = world_tables();
    REQUIRE(world_db_load(t.db, again, msg));
    CHECK(msg.find("loaded globals 1") == 0);
    CHECK(msg.find("stored as they are: bans") != std::string::npos);
    CHECK(same_records(world.chars.data(), chars.data(), chars.size(), character_fields, character_field_count));
    CHECK(same_records(world.items.data(), items.data(), items.size(), item_record_fields, item_record_field_count));
    CHECK(same_records(world.effects.data(), effects.data(), effects.size(), effect_record_fields,
                       effect_record_field_count));
    CHECK(same_records(world.char_templates.data(), tchars.data(), tchars.size(), character_fields,
                       character_field_count));
    CHECK(same_records(world.item_templates.data(), titems.data(), titems.size(), item_record_fields,
                       item_record_field_count));
    CHECK(memcmp(world.map.data(), map.data(), MAPSIZE) == 0);
    CHECK(memcmp(world.globals.data(), &globs, sizeof(globs)) == 0);

    /* nothing changed since the load: an empty snapshot */
    std::vector<Change> c;
    for (auto &table : again) {
        table->diff(c);
    }
    CHECK(c.empty());
    world.chars[5].gold += 1;
    Tile::at(3, 3)->it = 1;
    for (auto &table : again) {
        table->diff(c);
    }
    CHECK(c.size() == 2);
}

namespace {

/* a table whose writes fail while <fail> is set, recording what it wrote */
struct FlakyTable : public SlotTable {
    static bool fail;
    static std::vector<std::pair<size_t, int>> written; /* id, value */

    const char *name() const override
    {
        return "flaky";
    }
    bool save_all(Db &) override
    {
        return true;
    }
    int load_all(Db &, size_t *) override
    {
        return 0;
    }
    size_t diff(std::vector<Change> &) override
    {
        return 0;
    }
    bool write(Db &, const Change *b, const Change *e) const override
    {
        if (fail) {
            return false;
        }
        for (const Change *c = b; c < e; c++) {
            written.push_back({c->id, c->bytes.empty() ? -1 : c->bytes[0]});
        }
        return true;
    }
};

bool FlakyTable::fail = false;
std::vector<std::pair<size_t, int>> FlakyTable::written;

Change change(const SlotTable *t, size_t id, int value)
{
    return Change{t, id, std::vector<unsigned char>(1, (unsigned char)value)};
}

} // namespace

TEST_CASE("SnapshotWriter: batches commit on its thread; a failed one is retried with the next")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    FlakyTable flaky;
    SnapshotWriter w;

    FlakyTable::fail = false;
    FlakyTable::written.clear();
    w.start(&t.db);

    w.submit({change(&flaky, 1, 10), change(&flaky, 2, 20)});
    w.drain();
    CHECK(FlakyTable::written.size() == 2);
    CHECK(w.stats().batches == 1);

    FlakyTable::fail = true;
    w.submit({change(&flaky, 1, 11), change(&flaky, 3, 30)});
    w.drain();
    CHECK(w.stats().failures == 1);
    CHECK(w.stats().retrying == 2);

    /* the next batch carries the failed changes; record 1 only in its newest version */
    FlakyTable::fail = false;
    FlakyTable::written.clear();
    w.submit({change(&flaky, 1, 12), change(&flaky, 4, 40)});
    w.drain();
    CHECK(w.stats().retrying == 0);
    std::vector<std::pair<size_t, int>> want = {{1, 12}, {3, 30}, {4, 40}};
    CHECK(FlakyTable::written == want);

    w.stop();
    CHECK_FALSE(w.running());
}
