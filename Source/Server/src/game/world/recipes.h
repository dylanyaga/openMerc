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
 * The crafting recipes: what two items make together (game().recipes).
 * They are content: the TOML files in content/recipes/ (storage/content.cpp), loaded
 * into world.db's recipe tables (storage/db/recipes_db.h), from there into
 * this at start-up. The recipe item kinds read them
 * (game/items/kinds/crafting.cpp).
 *
 * A book is one kind of craft: rows of (base, ingredient) -> result, where
 * the base is the item used and the ingredient the one in the hand (0 =
 * nothing in the hand), or a refusal with its text instead of a result;
 * and what the user is told when no row fits (miss, empty = nothing).
 * Numbers are item template numbers.
 */
#ifndef OPENMERC_RECIPES_H
#define OPENMERC_RECIPES_H

#include <set>
#include <string>
#include <vector>

class RecipeBook {
  public:
    struct Row {
        int base = 0, ingredient = 0;
        int result = 0;      /* the template made; 0 with a refusal */
        std::string refusal; /* what the user is told instead */

        bool operator==(const Row &) const = default;
    };

    std::string miss; /* told when no row fits; empty: nothing */
    int font = 0;     /* the log font of miss and the refusals */
    std::vector<Row> rows;

    /* the row for this pair, or nullptr */
    const Row *find(int base, int ingredient) const;

    bool operator==(const RecipeBook &) const = default;
};

class Recipes {
  public:
    RecipeBook potion; /* a flask or potion + a herb */
    RecipeBook ring;   /* a plain ring + a gem */
    RecipeBook polish; /* a piece of gold or silver, nothing in the hand */
    RecipeBook amulet; /* two parts of an amulet */
    /* what a soulstone puts its power into (weapons and armour) */
    std::set<int> soulstone_equipment;

    /* the books with their names (the TOML files' and the tables'), in
       the order they are stored */
    struct Named {
        const char *name;
        RecipeBook *book;
    };
    std::vector<Named> books();
};

#endif
