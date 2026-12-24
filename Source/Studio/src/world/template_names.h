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

    /* by number; one of several with the same name has its number behind it, as the server's dump writes them */
    explicit TemplateNames(const MapData &map)
    {
        std::map<std::string, int> of_name;

        for (const ItemTemplate &t : map.item_templates) {
            const std::string name = t.name.substr(0, t.name.find_last_not_of(' ') + 1);

            names[t.number] = name;
            of_name[name] += !t.deleted;
        }
        for (auto &[number, name] : names) {
            if (of_name.at(name) > 1) {
                name += " (" + std::to_string(number) + ")";
            }
        }
    }
    /* only while this object lives */
    RecipeTemplates templates() const
    {
        return {MAXTITEM, [this](int n) { return names.count(n) != 0; },
                [this](int n) {
                    const auto f = names.find(n);

                    return f == names.end() ? std::string() : f->second;
                }};
    }
};

#endif
