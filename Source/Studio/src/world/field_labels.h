/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the numbers and texts of a character or item record mean: the names of the attributes, skills, worn places,
   an NPC's phrases and its data slots, and an item driver's data slots (Common/labels.h, the server's admin app has
   the same). */
#pragma once

#include <string>
#include <vector>
#include "Common/toml.h"

enum class RecordKind {
    Item,
    Character
};

/* The names of the elements (or rows) of field `key` of `record`, `count` of them; an empty name = nothing known.
   All empty (or an empty vector) when the field has no labels. */
std::vector<std::string> field_labels(RecordKind kind, const std::string &key, const TomlTable &record, size_t count);

/* The headings of a row of `count` boxes: a stat's (attrib, skill, hp, endurance, mana: an item's three, a
   character's five) or an item's pair (light, sprite, armor...). Empty for any other field. */
std::vector<std::string> field_columns(RecordKind kind, const std::string &key, size_t count);

/* what one of a list's numbered slots is, for the lists without names of their own ("patrol stop") */
std::string slot_noun(const std::string &key);

/* the item driver's name and what it does, or "" */
std::string driver_title(int driver);
