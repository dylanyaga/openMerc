/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The box of one field of a record: a number by what it means (flags, a colour, a sprite, something chosen by name), a
   text, a table of numbers. */
#ifndef STUDIO_FIELD_BOX_H
#define STUDIO_FIELD_BOX_H

#include <string>
#include <vector>
#include "app/sprite_chooser.h"
#include "app/template_picker.h"
#include "Common/toml.h"
#include "world/field_refs.h"
#include "world/map_data.h"
#include "world/named_flags.h"

/* the lists a number that points to a template, or a skill, is chosen from; each made when a form first needs it */
struct RefLists {
    const MapData *map = nullptr;
    std::vector<PickEntry> items, chars, skills, topics;
    std::vector<std::string> skill_names;
    bool items_made = false, chars_made = false, skills_made = false;

    const std::vector<PickEntry> &of(RefKind k);
};

/* true when the user changed it. `flags` names the bits of a "flags" field; without `refs` a number that points to
   something is a number like any other. */
bool field_box(const std::string &key, TomlValue &v, const std::vector<NamedFlag> *flags, const SpriteChoice *choice,
               RecordKind kind, const TomlTable &record, RefLists *refs = nullptr);

#endif
