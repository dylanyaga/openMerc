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
 * The crafting recipes (game/world/recipes.h) in world.db (schema version 8):
 * recipe_books (a book's miss text and font), recipes (its rows) and
 * soulstone_equipment, as one SlotTable (record_db.h).
 */
#ifndef OPENMERC_RECIPES_DB_H
#define OPENMERC_RECIPES_DB_H

#include <cstddef>
#include <vector>

#include "storage/db/record_db.h"

class Recipes;

class RecipesTable : public SlotTable {
  public:
    explicit RecipesTable(Recipes &recipes);
    const char *name() const override
    {
        return "recipes";
    }
    bool save_all(Db &db) override;
    /* an empty database (no books) loads as 0: the recipes stay as they are */
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    Recipes &recipes_;
    std::vector<unsigned char> copy_;
};

#endif
