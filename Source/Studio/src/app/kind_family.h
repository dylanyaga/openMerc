/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A family of placed items that comes in kinds, one to an item driver (the spawners, the loot): its left panel, which
   lists them by kind, and its "add new" wizard. What the families differ in is a const KindFamily. */
#ifndef STUDIO_KIND_FAMILY_H
#define STUDIO_KIND_FAMILY_H

#include <string>
#include <vector>
#include "app/item_panel.h"
#include "app/wizard.h"
#include "app/wizard_steps.h"

struct KindName {
    int driver;
    const char *name;
    const char *what; /* what it does, as the wizard and the list's tips say it */
};

/* the names out of a family's own table of kinds, in its order */
template <class Kind> std::vector<KindName> kind_names(const Kind *(*table)(int &count))
{
    int count = 0;
    const Kind *kinds = table(count);
    std::vector<KindName> out;

    for (int k = 0; k < count; k++) {
        out.push_back({kinds[k].driver, kinds[k].name, kinds[k].what});
    }
    return out;
}

struct KindFamily {
    std::vector<KindName> kinds; /* in the order the list shows them */
    /* what an item calls up or gives, in a few words, and what is wrong with it */
    std::string (*summary)(const MapData &map, const PlacedItem &it);
    std::vector<std::string> (*problems)(const MapData &map, const TomlTable &item);

    /* the list's words */
    const char *add; /* the button that opens the wizard */
    const char *filter_hint;
    const char *problems_only; /* the check box */
    const char *plural;
    const char *summary_title; /* the column */

    /* the wizard's title, its step for what the new item calls up or gives, and its settings; the last step says
       `contents_title` and lists `contents`, with a line on the kind when it has one */
    const char *wizard_title;
    const char *content_step;
    void (*content)(const MapData &map, int driver, TomlTable &fields);
    void (*settings)(const MapData &map, int driver, TomlTable &fields);
    const char *contents_title;
    std::vector<std::string> (*contents)(const MapData &map, const TomlTable &fields);
    const char *(*note)(int driver);
    /* the first step that a problem holds up: the content when nothing that can be wrong is set after it */
    int checked_from;
};

/* the steps every one of the wizards has */
inline constexpr int KIND_STEP_CONTENT = 2, KIND_STEP_SETTINGS = 3;

struct KindUi {
    bool problems_only = false;
    Wizard frame; /* the wizard: which kind (an index into KindFamily::kinds, -1 = not chosen) and the new template */
    int kind = -1;
    LookDraft draft;
};

/* the left panel: the wizard's button, then the templates or the family's items on the map by kind */
void kind_list(const KindFamily &family, Editor &ed, const MapData &map, ItemUi &ui, KindUi &state);

#endif
