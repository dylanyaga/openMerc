/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/field_refs.h"

#include "world/loot.h"
#include "world/spawners.h"

RefKind field_ref(RecordKind kind, const std::string &key)
{
    if (kind == RecordKind::Item) {
        return key == "temp" ? RefKind::ItemTemplate : RefKind::None;
    }
    if (key == "item" || key == "worn" || key == "citem" || key == "npc_sale" || key == "npc_want_item" ||
        key == "npc_give_item") {
        return RefKind::ItemTemplate;
    }
    if (key == "temp" || key == "npc_protect_template") {
        return RefKind::CharTemplate;
    }
    if (key == "npc_know_area") {
        return RefKind::Topic;
    }
    return RefKind::None;
}
