/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Fields that hold the number of something else (an NPC's carried and worn items are item template numbers), so a
   form can show the name of what the number points to. */
#ifndef STUDIO_FIELD_REFS_H
#define STUDIO_FIELD_REFS_H

#include <string>
#include "world/field_labels.h"
#include "world/map_data.h"

enum class RefKind {
    None,
    ItemTemplate,
    CharTemplate,
    Topic /* what an NPC knows about (map.knowledge) */
};

/* what the numbers of field `key` of a record of `kind` point to */
RefKind field_ref(RecordKind kind, const std::string &key);

#endif
