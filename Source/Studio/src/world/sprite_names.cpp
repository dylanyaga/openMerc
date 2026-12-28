/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/sprite_names.h"
#include "world/record_file.h"

void SpriteNames::build(const MapData &map, const ArtLibrary &art)
{
    names.clear();
    auto add = [&](int sprite, const std::string &name) {
        if (sprite > 0 && !name.empty()) {
            names.emplace(sprite, name); /* the first one to claim a sprite names it */
        }
    };

    for (const Art &a : art.entries) {
        if (a.kind == ArtKind::Character) {
            add(a.first(), a.name);
        }
    }
    for (const ItemTemplate &t : map.item_templates) {
        if (const TomlValue *sp = toml_find(t.table, "sprite"); sp && !sp->array.empty()) {
            add((int)sp->array[0].integer, t.name);
        }
    }
    for (const Npc &n : map.npcs) {
        add(n.sprite, n.name);
    }
    for (const PlacedItem &p : map.items) {
        if (!p.deleted) {
            add(p.sprite, p.name);
        }
    }
}

void SpriteNames::name(int sprite, const std::string &is)
{
    names[sprite] = is;
}

std::string SpriteNames::of(int sprite) const
{
    const auto at = names.find(sprite);

    return at == names.end() ? std::string() : at->second;
}

std::string sprite_name(const NumberedSprites &sprites, int nr)
{
    const SpritePicture *const p = sprites.picture(nr);

    return p ? p->name : nr ? "no picture (" + std::to_string(nr) + ")" : "none";
}

SpriteNames &sprite_names()
{
    static SpriteNames names;

    return names;
}
