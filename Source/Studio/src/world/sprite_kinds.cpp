/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/sprite_kinds.h"
#include "gfx/sprite_files.h"

namespace {

const int KINDS = 65536;
const int CHARACTER_SHEET = 1024; /* sprites a character's base number reaches */

} // namespace

void SpriteKinds::build(const MapData &map, const ArtLibrary *art)
{
    kind.assign(KINDS, (unsigned char)SpriteKind::Interface);
    for (const Npc &n : map.npcs) {
        for (int nr = n.sprite; n.sprite && nr < n.sprite + CHARACTER_SHEET && nr < KINDS; nr++) {
            kind[(size_t)nr] = (unsigned char)SpriteKind::Character;
        }
    }
    /* the numbers kept for new sprites lie above every file and every character's sheet */
    for (int nr = FIRST_NEW_SPRITE; nr <= ITEM_SPRITE_MAX; nr++) {
        kind[(size_t)nr] = (unsigned char)SpriteKind::Spare;
    }
    for (const Art &a : art ? art->entries : std::vector<Art>()) { /* added characters, worn yet or not */
        for (int nr = a.first; a.kind == ArtKind::Character && nr < a.first + a.count && nr < KINDS; nr++) {
            kind[(size_t)nr] = (unsigned char)SpriteKind::Character;
        }
    }
    /* whatever a tile or an item uses is a world sprite, whatever its number */
    auto use = [&](int nr) {
        if (nr > 0 && nr < KINDS) {
            kind[(size_t)nr] = (unsigned char)SpriteKind::Used;
        }
    };
    auto use_sprites = [&](const TomlTable &t) {
        if (const TomlValue *s = table_find(t, "sprite")) {
            if (s->type == TomlValue::Type::array) {
                for (const TomlValue &e : s->array) {
                    use((int)e.integer);
                }
            } else {
                use((int)s->integer);
            }
        }
    };

    for (const Tile &t : map.tiles) {
        use(t.sprite);
        use(t.fsprite);
        use(t.decor);
    }
    for (const PlacedItem &it : map.items) {
        use_sprites(it.table);
    }
    for (const ItemTemplate &it : map.item_templates) {
        use_sprites(it.table); /* (a removed template's table is empty) */
    }
}

SpriteKind SpriteKinds::of(int sprite) const
{
    if (sprite < 0 || sprite >= KINDS || kind.empty()) {
        return SpriteKind::Interface;
    }
    return (SpriteKind)kind[(size_t)sprite];
}

std::vector<int> SpriteKinds::used(const std::vector<int> &all) const
{
    std::vector<int> out;

    for (int nr : all) {
        if (of(nr) == SpriteKind::Used) {
            out.push_back(nr);
        }
    }
    return out;
}

std::vector<int> SpriteKinds::spare(const std::vector<int> &all) const
{
    std::vector<int> out;

    for (int nr : all) {
        if (of(nr) == SpriteKind::Spare) {
            out.push_back(nr);
        }
    }
    return out;
}

std::vector<int> SpriteKinds::usable(const std::vector<int> &all) const
{
    std::vector<int> out;

    for (int nr : all) {
        const SpriteKind k = of(nr);

        if (k == SpriteKind::Used || k == SpriteKind::Spare) {
            out.push_back(nr);
        }
    }
    return out;
}

std::vector<int> SpriteKinds::not_character(const std::vector<int> &all) const
{
    std::vector<int> out;

    for (int nr : all) {
        if (of(nr) != SpriteKind::Character) {
            out.push_back(nr);
        }
    }
    return out;
}
