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

#include "Common/skill_table.h"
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
    if (key == "npc_teach_skill") {
        return RefKind::Skill;
    }
    return RefKind::None;
}

std::string ref_name(const MapData &map, RefKind ref, int n)
{
    switch (ref) {
    case RefKind::ItemTemplate: {
        const ItemTemplate *t = item_template_of(map, n);

        return t ? t->name : "";
    }
    case RefKind::CharTemplate: {
        const Npc *c = n > 0 ? char_template(map, n) : nullptr;

        return c ? c->name : "";
    }
    case RefKind::Skill:
        return n >= 0 && n < MAXSKILL ? skill_table[n].name : "";
    case RefKind::None:
        break;
    }
    return "";
}
