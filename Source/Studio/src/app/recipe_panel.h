/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Recipes workspace: the crafting books (what two items make together) and the soulstone's equipment, edited as
   tables. It has no map; it fills the middle of the window. */
#ifndef STUDIO_RECIPE_PANEL_H
#define STUDIO_RECIPE_PANEL_H

#include <string>
#include <unordered_map>
#include <vector>
#include "edit/editor.h"
#include "world/map_data.h"

struct RecipeUi {
    int book = 0; /* the chosen book (Recipes::books() order), or the number of books for the soulstone's list */
    Recipes form; /* what is being edited: it follows the map's recipes while nothing is being typed */
    bool form_ready = false;
    RecipeBook::Row draft; /* the row about to be added */
    int draft_for = -1;    /* the book the draft belongs to */
    char filter[64] = {};  /* the template picker's filter */
    /* the item templates by number, for the pickers (built once) */
    struct Entry {
        int number;
        std::string name, lower;
    };
    std::vector<Entry> templates;
    std::unordered_map<int, size_t> at; /* number -> index into templates */
};

/* the list of books on the left */
void recipe_list(const Editor &ed, const MapData &map, RecipeUi &ui);
/* the chosen book's table in the middle; returns what to say */
std::string recipe_editor(Editor &ed, const MapData &map, RecipeUi &ui);
/* what the chosen book is for */
void recipe_help(const MapData &map, const RecipeUi &ui);

#endif
