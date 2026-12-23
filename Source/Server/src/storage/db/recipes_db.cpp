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
 * The crafting recipes in world.db (recipes_db.h). The snapshot writer gets
 * them as bytes (record_db.h's Change): every book and the soulstone's
 * equipment, encoded here, so write() needs nothing from the game.
 */
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/recipes_db.h"
#include "game/world/recipes.h"

namespace {

void encode(Recipes &r, ByteWriter &out)
{
    auto books = r.books();

    out.integer((int64_t)books.size());
    for (auto &nb : books) {
        out.text(nb.name);
        out.text(nb.book->miss);
        out.integer(nb.book->font);
        out.integer((int64_t)nb.book->rows.size());
        for (const RecipeBook::Row &row : nb.book->rows) {
            out.integer(row.base);
            out.integer(row.ingredient);
            out.integer(row.result);
            out.text(row.refusal);
        }
    }
    out.integer((int64_t)r.soulstone_equipment.size());
    for (int t : r.soulstone_equipment) {
        out.integer(t);
    }
}

bool write_recipes(Db &db, ByteReader in)
{
    if (!db.exec("DELETE FROM recipes; DELETE FROM recipe_books; DELETE FROM soulstone_equipment")) {
        return false;
    }
    Stmt book(db, "INSERT INTO recipe_books (book, miss, font) VALUES (?, ?, ?)");
    Stmt row(db, "INSERT INTO recipes (book, base, ingredient, result, refusal) VALUES (?, ?, ?, ?, ?)");
    Stmt soul(db, "INSERT INTO soulstone_equipment (temp) VALUES (?)");

    for (int64_t nbooks = in.integer(); nbooks > 0; nbooks--) {
        std::string name = in.text(), miss = in.text();
        int64_t font = in.integer();

        book.reset();
        book.bind(1, name).bind(2, miss).bind(3, font);
        if (!book.run()) {
            return false;
        }
        for (int64_t nrows = in.integer(); nrows > 0; nrows--) {
            int64_t base = in.integer(), ingredient = in.integer(), result = in.integer();
            std::string refusal = in.text();

            row.reset();
            row.bind(1, name).bind(2, base).bind(3, ingredient).bind(4, result);
            if (refusal.empty()) {
                row.bind_null(5);
            } else {
                row.bind(5, refusal);
            }
            if (!row.run()) {
                return false;
            }
        }
    }
    for (int64_t n = in.integer(); n > 0; n--) {
        soul.reset();
        soul.bind(1, in.integer());
        if (!soul.run()) {
            return false;
        }
    }
    return true;
}

int load(Recipes &recipes, Db &db, size_t &rows)
{
    Recipes loaded;
    size_t n = 0, nbooks = 0;

    for (auto &nb : loaded.books()) {
        Stmt book(db, "SELECT miss, font FROM recipe_books WHERE book = ?");

        book.bind(1, std::string(nb.name));
        if (book.step()) {
            nb.book->miss = book.text(0);
            nb.book->font = book.integer(1);
            nbooks++;
        }
        if (book.failed()) {
            return -1;
        }
        Stmt st(db, "SELECT base, ingredient, result, refusal FROM recipes WHERE book = ? ORDER BY base, ingredient");

        st.bind(1, std::string(nb.name));
        while (st.step()) {
            nb.book->rows.push_back({st.integer(0), st.integer(1), st.integer(2), st.is_null(3) ? "" : st.text(3)});
            n++;
        }
        if (st.failed()) {
            return -1;
        }
    }
    Stmt soul(db, "SELECT temp FROM soulstone_equipment ORDER BY temp");

    while (soul.step()) {
        loaded.soulstone_equipment.insert(soul.integer(0));
        n++;
    }
    if (soul.failed()) {
        return -1;
    }
    if (!nbooks) {
        return 0;
    }
    recipes = std::move(loaded);
    rows = n;
    return 1;
}

} // namespace

EncodedTable recipes_table(Recipes &recipes)
{
    return EncodedTable({.name = "recipes",
                         .encode = [&recipes](ByteWriter &out) { encode(recipes, out); },
                         .write = write_recipes,
                         .load = [&recipes](Db &db, size_t &rows) { return load(recipes, db, rows); }});
}
