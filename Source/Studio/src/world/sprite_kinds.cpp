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

namespace {

const int KINDS = 65536;
/* the client's interface sprites (Client core/common.h SPR_*): the cursors, panels, ranks, font and look window */
const int INTERFACE_END = 999;
const int PACKET_FIRST = 1012, PACKET_LAST = 1025; /* the packet and interface box icons */
const int CHARACTER_SHEET = 1024;                  /* sprites a character's base number reaches */

} // namespace

void SpriteKinds::build(const MapData &map)
{
    kind.assign(KINDS, (unsigned char)SpriteKind::Other);
    for (int nr = 0; nr < INTERFACE_END; nr++) {
        kind[(size_t)nr] = (unsigned char)SpriteKind::Interface;
    }
    for (int nr = PACKET_FIRST; nr <= PACKET_LAST; nr++) {
        kind[(size_t)nr] = (unsigned char)SpriteKind::Interface;
    }
    for (const Npc &n : map.npcs) {
        for (int nr = n.sprite; n.sprite && nr < n.sprite + CHARACTER_SHEET && nr < KINDS; nr++) {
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
    }
    for (const PlacedItem &it : map.items) {
        use_sprites(it.table);
    }
    for (const ItemTemplate &it : map.item_templates) {
        use_sprites(it.table);
    }
}

SpriteKind SpriteKinds::of(int sprite) const
{
    if (sprite < 0 || sprite >= KINDS || kind.empty()) {
        return SpriteKind::Other;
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

std::vector<int> SpriteKinds::not_interface_or_character(const std::vector<int> &all) const
{
    std::vector<int> out;

    for (int nr : all) {
        const SpriteKind k = of(nr);

        if (k == SpriteKind::Used || k == SpriteKind::Other) {
            out.push_back(nr);
        }
    }
    return out;
}
