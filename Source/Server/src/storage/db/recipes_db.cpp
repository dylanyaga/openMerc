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

void put_int(std::vector<unsigned char> &b, int64_t v)
{
    unsigned char x[8];

    memcpy(x, &v, sizeof(x));
    b.insert(b.end(), x, x + sizeof(x));
}

void put_text(std::vector<unsigned char> &b, const std::string &s)
{
    put_int(b, (int64_t)s.size());
    b.insert(b.end(), s.begin(), s.end());
}

/* reads back what put_int/put_text wrote */
struct Reader {
    const std::vector<unsigned char> &b;
    size_t p = 0;

    int64_t integer()
    {
        int64_t v;

        memcpy(&v, b.data() + p, sizeof(v));
        p += sizeof(v);
        return v;
    }
    std::string text()
    {
        size_t n = (size_t)integer();
        std::string s((const char *)b.data() + p, n);

        p += n;
        return s;
    }
};

std::vector<unsigned char> encode(Recipes &r)
{
    std::vector<unsigned char> b;
    auto books = r.books();

    put_int(b, (int64_t)books.size());
    for (auto &nb : books) {
        put_text(b, nb.name);
        put_text(b, nb.book->miss);
        put_int(b, nb.book->font);
        put_int(b, (int64_t)nb.book->rows.size());
        for (const RecipeBook::Row &row : nb.book->rows) {
            put_int(b, row.base);
            put_int(b, row.ingredient);
            put_int(b, row.result);
            put_text(b, row.refusal);
        }
    }
    put_int(b, (int64_t)r.soulstone_equipment.size());
    for (int t : r.soulstone_equipment) {
        put_int(b, t);
    }
    return b;
}

bool write_recipes(Db &db, const std::vector<unsigned char> &bytes)
{
    Reader in{bytes};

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

} // namespace

RecipesTable::RecipesTable(Recipes &recipes) : recipes_(recipes), copy_(encode(recipes))
{}

bool RecipesTable::save_all(Db &db)
{
    copy_ = encode(recipes_);
    return write_recipes(db, copy_);
}

int RecipesTable::load_all(Db &db, size_t *rows)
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
    recipes_ = std::move(loaded);
    copy_ = encode(recipes_);
    if (rows) {
        *rows = n;
    }
    return 1;
}

size_t RecipesTable::diff(std::vector<Change> &out)
{
    std::vector<unsigned char> now = encode(recipes_);

    if (now == copy_) {
        return 0;
    }
    copy_ = now;
    out.push_back({this, 0, std::move(now)});
    return 1;
}

bool RecipesTable::write(Db &db, const Change *begin, const Change *end) const
{
    for (const Change *c = begin; c < end; c++) {
        if (!write_recipes(db, c->bytes)) {
            return false;
        }
    }
    return true;
}
