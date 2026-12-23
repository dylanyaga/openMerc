/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The item templates as the recipe files see them: which numbers there are, and their names for the comments. */
#ifndef STUDIO_TEMPLATE_NAMES_H
#define STUDIO_TEMPLATE_NAMES_H

#include <map>
#include <string>
#include "Common/recipe_text.h"
#include "world/map_data.h"

struct TemplateNames {
    std::map<int, std::string> names;

    explicit TemplateNames(const MapData &map)
    {
        for (const ItemTemplate &t : map.item_templates) {
            names[t.number] = t.name;
        }
    }
    /* only while this object lives */
    RecipeTemplates templates() const
    {
        return {MAX_ITEM_TEMPLATES, [this](int n) { return names.count(n) != 0; },
                [this](int n) {
                    const auto f = names.find(n);

                    return f == names.end() ? std::string() : f->second;
                }};
    }
};

#endif
