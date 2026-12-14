/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The recipe files: their text and their reading, as the server's dump-content and load-content (and Studio) do it.
   The item templates are the caller's: it says which numbers exist and what they are called. */
#pragma once

#include <functional>
#include <string>
#include "Common/recipe_data.h"
#include "Common/toml.h"

struct RecipeTemplates {
    int limit = 0;                        /* template numbers are 0..limit-1 */
    std::function<bool(int)> used;        /* is there an item template of this number */
    std::function<std::string(int)> name; /* its name for a comment (writing only) */
};

/* the file "<name>.toml" of a book, and "soulstone.toml" */
extern const char *const SOULSTONE_FILE;

std::string book_toml(const char *name, const RecipeBook &b, const RecipeTemplates &temps);
std::string soulstone_toml(const std::set<int> &equipment, const RecipeTemplates &temps);

/* `err` says what is wrong; every template number must exist (`used`) */
bool book_from_toml(const TomlTable &t, RecipeBook &b, const RecipeTemplates &temps, std::string &err);
bool soulstone_from_toml(const TomlTable &t, std::set<int> &equipment, const RecipeTemplates &temps, std::string &err);
