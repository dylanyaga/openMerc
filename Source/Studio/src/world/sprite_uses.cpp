/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/sprite_uses.h"

#include <algorithm>
#include <set>
#include "Common/pictures.h"
#include "Common/sprite_change.h"
#include "world/words.h"

namespace {

/* the sprites a record is drawn with, as a tile, an item or somebody who wears it */
std::vector<int64_t> sprites_in(const TomlTable &t)
{
    std::vector<int64_t> out = {table_int(t, "sprite"), table_int(t, "sprite_override")};

    if (const TomlValue *const s = toml_find(t, "sprite")) {
        for (const TomlValue &one : s->array) {
            out.push_back(one.integer);
        }
    }
    return out;
}

} // namespace

bool drawn_by_the_game(const std::string &sprite)
{
    const auto is_of_it = [&sprite](const char *picture) {
        return is_picture_of(picture, sprite);
    };

    return std::ranges::any_of(PICTURE_NAMES, is_of_it) || std::ranges::any_of(WINDOW_PICTURES, is_of_it) ||
           std::ranges::any_of(STUDIO_PICTURES, is_of_it);
}

void SpriteUses::count(const MapData &map, const NumberedSprites &sprites)
{
    const std::vector<NamedSprite> &all = sprites.book().sprites();
    const std::vector<SpritePicture> &pictures = sprites.book().pictures();
    std::vector<int> whose((size_t)sprites.end(), -1); /* by number: a place in `all` */
    const auto sprite_of = [&whose](int64_t nr) {
        return nr > 0 && nr < (int64_t)whose.size() ? whose[(size_t)nr] : -1;
    };
    const auto say = [&](int sprite, const std::string &line) {
        lines[all[(size_t)sprite].name].push_back(line);
    };
    const auto say_all = [&](const TomlTable &t, const std::string &line) {
        std::set<int> its;

        for (const int64_t nr : sprites_in(t)) {
            its.insert(sprite_of(nr));
        }
        for (const int sprite : its) {
            if (sprite >= 0) {
                say(sprite, line);
            }
        }
    };
    std::vector<size_t> tiles(all.size() + 1), items(all.size() + 1);

    lines.clear();
    for (size_t nr = 1; nr < whose.size(); nr++) {
        const SpritePicture *const p = sprites.picture((int)nr);

        whose[nr] = p ? p->sprite : -1;
    }
    for (size_t i = 0; i < all.size(); i++) {
        if (drawn_by_the_game(all[i].name)) {
            say((int)i, "The game itself, by this name");
        }
    }
    for (size_t i = 0; i < all.size(); i++) {
        std::set<int> lows;

        for (int p = all[i].first; p < all[i].first + all[i].count; p++) {
            lows.insert(pictures[(size_t)pictures[(size_t)p].low].sprite);
        }
        lows.erase((int)i);
        for (const int low : lows) {
            say(low, "The sprite " + all[i].name + ", while walls are hidden");
        }
    }
    for (const NamedSprite &s : all) {
        if (const int p = s.variant_of.empty() ? -1 : sprites.book().find(s.variant_of); p >= 0) {
            say(pictures[(size_t)p].sprite, "The sprite " + s.name + (s.set.empty() ? ", its variant" : ", its copy"));
        }
    }
    for (const Tile &t : map.tiles) {
        const int ground = sprite_of(t.sprite), on_it = sprite_of(t.fsprite), decor = sprite_of(t.decor);

        tiles[(size_t)(ground + 1)]++;
        tiles[(size_t)(on_it + 1)] += on_it != ground;
        tiles[(size_t)(decor + 1)] += decor != ground && decor != on_it;
    }
    for (const PlacedItem &it : map.items) {
        std::set<int> its;

        for (const int64_t nr : sprites_in(it.table)) {
            its.insert(sprite_of(nr));
        }
        for (const int sprite : its) {
            items[(size_t)(sprite + 1)]++;
        }
    }
    for (size_t i = 0; i < all.size(); i++) {
        if (tiles[i + 1]) {
            say((int)i, counted(tiles[i + 1], "map tile"));
        }
        if (items[i + 1]) {
            say((int)i, counted(items[i + 1], "placed item"));
        }
    }
    for (const ItemTemplate &t : map.item_templates) {
        say_all(t.table, "Item kind " + std::to_string(t.number) + "  " + t.name);
    }
    for (const Npc &n : map.npcs) {
        say_all(n.table, "NPC " + std::to_string(n.number) + "  " + n.name);
    }
    for (const SpecialArmor &a : map.tables.special_armor) {
        if (const int sprite = sprite_of(sprites.number_of(a.sprite)); sprite >= 0) {
            say(sprite, "The table of special armor, for item kind " + std::to_string(a.item));
        }
    }
}

const std::vector<std::string> &SpriteUses::of(const std::string &sprite) const
{
    static const std::vector<std::string> none;
    const auto at = lines.find(sprite);

    return at == lines.end() ? none : at->second;
}
