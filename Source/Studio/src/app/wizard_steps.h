/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The steps the "add a new ..." wizards have in common: what it does, what it starts from, how it looks and what
   it is called; and the finish of one that makes an item template. */
#ifndef STUDIO_WIZARD_STEPS_H
#define STUDIO_WIZARD_STEPS_H

#include <functional>
#include <vector>
#include "app/item_panel.h"

/* a new record in the making */
struct LookDraft {
    int base = -1;    /* the template it starts from, index into the templates */
    TomlTable fields; /* the new template as it stands */
    char name[40] = {};
    char description[200] = {};
};

/* starts the draft over from template `base`, whose fields (as the wizard wants them) are `fields` */
void take_base(LookDraft &d, int base, TomlTable fields);

/* one row of the first step */
struct TypeChoice {
    const char *name;
    const char *what;
    bool usable; /* there is a template to start from */
};
/* the first step: a radio button for each; the index just picked, else -1 */
int choose_type(const std::vector<TypeChoice> &types, int chosen);

/* the second step for an item: the base (`take` is told another), picture, name, description and, with
   `blocks_option`, whether it blocks the way */
void choose_item_look(const MapData &map, const ItemUi &ui, LookDraft &d, const std::vector<int> &bases,
                      const std::function<void(int)> &take, bool blocks_option);

/* the last button: a new kind is made and armed, so the next click on the map places one */
void create_and_arm(Editor &ed, ItemUi &ui, const TomlTable &fields);
/* the same, but without a new kind where one is there that it can be placed from (kind_for_draft) */
void arm_draft(Editor &ed, const MapData &map, ItemUi &ui, const TomlTable &fields);
/* what the last step says about it: placed from which kind, or a new one */
void kind_note(const MapData &map, const TomlTable &fields);

#endif
