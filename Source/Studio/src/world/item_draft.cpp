/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/item_draft.h"
#include "world/anim.h"

#include <cctype>
#include "world/record_file.h"

namespace {

constexpr int64_t MOVEBLOCK_BIT = 1;

} // namespace

std::vector<int> bases_of_driver(const MapData &map, int driver_nr)
{
    std::vector<int> out;

    for (size_t i = 0; i < map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[i];

        if (!t.deleted && table_int(t.table, "driver") == driver_nr) {
            out.push_back((int)i);
        }
    }
    return out;
}

void set_draft_text(TomlTable &fields, const std::string &name, const std::string &description)
{
    std::string reference = name;

    for (char &c : reference) {
        c = (char)std::tolower((unsigned char)c);
    }
    table_set(fields, "name", string_value(name));
    table_set(fields, "reference", string_value(reference));
    table_set(fields, "description", string_value(description));
}

bool draft_blocks(const TomlTable &fields)
{
    return table_int(fields, "flags") & MOVEBLOCK_BIT;
}

void set_draft_blocks(TomlTable &fields, bool blocks)
{
    const int64_t flags = table_int(fields, "flags");

    table_set(fields, "flags", int_value(blocks ? flags | MOVEBLOCK_BIT : flags & ~MOVEBLOCK_BIT));
}

void add_look_problems(const TomlTable &fields, std::vector<std::string> &out)
{
    if (table_string(fields, "name").empty()) {
        out.push_back("it needs a name");
    }
    if (table_first(fields, "sprite") <= 0) {
        out.push_back("it needs a picture");
    }
}

void apply_art(TomlTable &fields, const Art &art)
{
    const TomlValue *old = toml_find(fields, "sprite");
    const bool two = old && old->type == TomlValue::Type::array && old->array.size() > 1 && old->array[1].integer;
    const int anim = art.status > 0 && object_anim(art.status) ? art.status : 0;
    TomlValue sprite, status;

    sprite.type = status.type = TomlValue::Type::array;
    sprite.array = {int_value(art.first), int_value(art.status == ART_PAIR ? art.first + 1 : two ? art.first : 0)};
    status.array = {int_value(anim), int_value(anim)};
    table_set(fields, "sprite", sprite);
    table_set(fields, "status", status);
}
