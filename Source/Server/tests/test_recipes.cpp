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
 * The crafting recipes (game/world/recipes.h) in world.db (storage/db/recipes_db.h):
 * the migration gives an old world exactly the recipes of content/recipes,
 * they survive world.db byte for byte, and the snapshot writer sees a change.
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/recipes_db.h"
#include "game/world/recipes.h"
#include "app/game.h"
#include "core/server.h"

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

size_t book_rows(Recipes &r)
{
    size_t n = 0;

    for (auto &nb : r.books()) {
        n += nb.book->rows.size();
    }
    return n;
}

} // namespace

TEST_CASE("recipes: an old world, migrated, holds exactly the recipes of content/recipes")
{
    OpenWorld w; /* the test world, made from content/ */
    TestDb t;    /* only the migrations: the recipes the code held */
    Recipes migrated;

    REQUIRE(recipes_table(migrated).load_all(t.db, nullptr) == 1);
    CHECK(book_rows(game().recipes) == 155); /* 117 potion, 24 ring, 2 polish, 12 amulet */
    CHECK(game().recipes.soulstone_equipment.size() == 69);
    auto a = migrated.books(), b = game().recipes.books();
    REQUIRE(a.size() == b.size());
    for (size_t n = 0; n < a.size(); n++) {
        CAPTURE(a[n].name);
        CHECK(*a[n].book == *b[n].book);
    }
    CHECK(migrated.soulstone_equipment == game().recipes.soulstone_equipment);
}

TEST_CASE("recipes: world.db keeps them as they are, and a change reaches it")
{
    OpenWorld w;
    TestDb t;
    Recipes &r = game().recipes;
    EncodedTable table = recipes_table(r);
    std::vector<Change> changes;

    CHECK(table.diff(changes) == 0); /* as loaded */

    r.potion.miss = "What?\n";
    r.potion.font = 2;
    r.ring.rows.push_back({999, 0, 0, "No \"quotes\" lost,\nnor lines.\n"});
    r.soulstone_equipment.insert(1);
    REQUIRE(table.diff(changes) == 1);
    CHECK(table.diff(changes) == 0); /* taken as saved */
    {
        Transaction tx(t.db);

        REQUIRE(table.write(t.db, changes.data(), changes.data() + changes.size()));
        REQUIRE(tx.commit());
    }
    Recipes back;

    REQUIRE(recipes_table(back).load_all(t.db, nullptr) == 1);
    CHECK(back.potion.miss == "What?\n");
    CHECK(back.potion.font == 2);
    const RecipeBook::Row *refused = back.ring.find(999, 0);
    REQUIRE(refused);
    CHECK(refused->result == 0);
    CHECK(refused->refusal == "No \"quotes\" lost,\nnor lines.\n");
    CHECK(back.soulstone_equipment.count(1) == 1);
    auto a = back.books(), b = r.books();
    for (size_t n = 0; n < a.size(); n++) {
        CAPTURE(a[n].name);
        CHECK(*a[n].book == *b[n].book);
    }
}

TEST_CASE("recipes: an empty database leaves the recipes alone")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    Recipes r;

    r.amulet.miss = "kept";
    REQUIRE(t.db.exec("DELETE FROM recipes; DELETE FROM recipe_books; DELETE FROM soulstone_equipment"));
    CHECK(recipes_table(r).load_all(t.db, nullptr) == 0);
    CHECK(r.amulet.miss == "kept");
}

TEST_CASE("recipes: a book finds a pair, in either order only if written so")
{
    RecipeBook b;

    b.rows = {{1, 2, 3, ""}, {4, 0, 5, ""}, {6, 7, 0, "no"}};
    REQUIRE(b.find(1, 2));
    CHECK(b.find(1, 2)->result == 3);
    CHECK_FALSE(b.find(2, 1));
    REQUIRE(b.find(4, 0));
    CHECK(b.find(4, 0)->result == 5);
    CHECK(b.find(6, 7)->refusal == "no");
    CHECK_FALSE(b.find(1, 0));
}
