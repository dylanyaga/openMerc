/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/art_library.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <map>
#include "Common/flags.h"
#include "Common/toml.h"
#include "gfx/sprite_files.h"
#include "world/words.h"
#include "world/map_data.h"
#include "world/text_search.h"

namespace {

struct KindFolder {
    ArtKind kind;
    const char *folder;
};
/* the first of a kind is where its new ones go */
constexpr KindFolder FOLDERS[] = {{ArtKind::Object, "things/"},
                                  {ArtKind::Object, "items/"},
                                  {ArtKind::Floor, "ground/"},
                                  {ArtKind::Wall, "scenery/"},
                                  {ArtKind::Character, "characters/"}};

/* the 2 of "lit.2"; 0: it has none */
int number_in(const std::string &part)
{
    const std::string last = part.substr(part.rfind('.') + 1);

    return last.find_first_not_of("0123456789") == std::string::npos ? std::atoi(last.c_str()) : 0;
}

/* the pictures with these numbers in a row as an asset */
Art asset(const NumberedSprites &sprites, const KindFolder &of, int first, int count, bool is_later)
{
    const SpritePicture &p = *sprites.picture(first);
    const std::string &sprite = sprites.book().sprites()[(size_t)p.sprite].name;
    const std::string part = picture_part(p.name),
                      next = count == 2 ? picture_part(sprites.picture(first + 1)->name) : "";
    Art a;

    a.name = sprite.substr(std::string(of.folder).size());
    if (is_later && !part.empty()) { /* its other pictures have numbers elsewhere */
        a.name += "." + part.substr(0, part.find('.'));
    }
    a.kind = of.kind;
    a.first = first;
    a.count = count;
    a.sprite = sprite;
    a.blocks = p.facts.blocks;
    a.light = p.facts.light;
    a.figure = p.facts.figure;
    if (of.kind == ArtKind::Character) {
        a.count = CHARACTER_BLOCK;
        a.name = p.facts.title.empty() ? a.name : p.facts.title;
    } else if (of.kind == ArtKind::Object) {
        a.status = p.facts.plays                                                              ? p.facts.plays
                   : count == 2 && !number_in(part) && !is_low_part(next) && a.figure.empty() ? ART_PAIR
                                                                                              : 0;
    }
    return a;
}

/* a run of numbers begins with it: it is not the lowered picture of another, nor a later one of several */
bool begins(const NumberedSprites &sprites, int number)
{
    const std::string part = picture_part(sprites.picture(number)->name);

    return !is_low_part(part) && number_in(part) <= 1;
}

} // namespace

const char *art_folder(ArtKind kind)
{
    return std::ranges::find(FOLDERS, kind, &KindFolder::kind)->folder;
}

std::string picture_part(const std::string &picture)
{
    const size_t dot = picture.find('.');

    return dot == std::string::npos ? "" : picture.substr(dot + 1);
}

bool is_low_part(const std::string &part)
{
    return part == "low" || part.starts_with("low.");
}

void ArtLibrary::read(const NumberedSprites &sprites)
{
    std::map<int, std::vector<int>> numbers; /* a sprite's, ascending */

    entries.clear();
    for (const auto &[number, name] : sprites.names()) {
        numbers[sprites.book().picture_of(name).sprite].push_back(number);
    }
    for (const auto &[sprite, all] : numbers) {
        const std::string &name = sprites.book().sprites()[(size_t)sprite].name;
        const auto of =
                std::ranges::find_if(FOLDERS, [&name](const KindFolder &f) { return name.starts_with(f.folder); });
        bool is_later = false;

        for (size_t from = 0, to = 0; of != std::end(FOLDERS) && from < all.size(); from = to) {
            for (to = from + 1; to < all.size() && all[to] == all[to - 1] + 1;) {
                to++;
            }
            if (begins(sprites, all[from])) {
                entries.push_back(asset(sprites, *of, all[from], (int)(to - from), is_later));
                is_later = true;
            }
        }
    }
    std::ranges::stable_sort(entries, {}, [](const Art &a) { return lower_text(a.name); });
}

const Art *ArtLibrary::at(int nr) const
{
    for (const Art &a : entries) {
        if (a.has(nr)) {
            return &a;
        }
    }
    return nullptr;
}

std::vector<std::string> art_uses(const MapData &map, const NumberedSprites &sprites, const std::string &sprite)
{
    std::vector<std::string> out;
    const int picture = sprites.book().find(sprite),
              wanted = picture < 0 ? -1 : sprites.book().picture_of(sprite).sprite;
    const auto ours = [&sprites, wanted](int64_t nr) {
        const SpritePicture *p = sprites.picture((int)nr);

        return p && p->sprite == wanted;
    };
    const auto draws = [&ours](const TomlTable &t) {
        const TomlValue *const s = toml_find(t, "sprite");

        if (ours(table_int(t, "sprite")) || ours(table_int(t, "sprite_override"))) {
            return true;
        }
        return s && std::ranges::any_of(s->array, [&ours](const TomlValue &v) { return ours(v.integer); });
    };
    int tiles = 0, items = 0;

    for (int y = 0; y < MAP_SIZE; y++) {
        for (int x = 0; x < MAP_SIZE; x++) {
            const Tile &t = map.at(x, y);

            tiles += ours(t.sprite) || ours(t.fsprite) || ours(t.decor);
        }
    }
    if (tiles) {
        out.push_back(counted((size_t)tiles, "map tile"));
    }
    for (const PlacedItem &it : map.items) {
        items += draws(it.table);
    }
    if (items) {
        out.push_back(counted((size_t)items, "placed item"));
    }
    for (const ItemTemplate &t : map.item_templates) {
        if (draws(t.table)) {
            out.push_back("Item kind " + std::to_string(t.number) + "  " + t.name);
        }
    }
    for (const Npc &n : map.npcs) {
        if (draws(n.table)) {
            out.push_back("NPC " + std::to_string(n.number) + "  " + n.name);
        }
    }
    for (const SpecialArmor &a : map.tables.special_armor) {
        if (ours(sprites.number_of(a.sprite))) {
            out.push_back("The table of special armor, for item kind " + std::to_string(a.item));
        }
    }
    return out;
}

std::vector<Scenery> scenery(const ArtLibrary &art, const std::string &want)
{
    const std::string lower = lower_text(want);
    std::vector<Scenery> out;

    for (size_t i = 0; i < art.entries.size(); i++) {
        const Art &a = art.entries[i];

        for (int k = 0; a.kind == ArtKind::Wall && k < a.count; k += 2) {
            const int sprite = a.first + k;
            const std::string name = a.count > 2 ? a.name + " " + std::to_string(k / 2 + 1) : a.name;

            if (want.empty() || has_text(name, lower) || std::to_string(sprite) == want) {
                out.push_back({name, sprite, a.blocks, (int)i});
            }
        }
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const Scenery &a, const Scenery &b) { return lower_text(a.name) < lower_text(b.name); });
    return out;
}

const char *blocks_text(uint32_t blocks)
{
    static const char *const TEXTS[] = {"blocks nothing", "blocks the way", "blocks the sight",
                                        "blocks the way and the sight"};

    return TEXTS[(blocks & MF_MOVEBLOCK ? 1 : 0) + (blocks & MF_SIGHTBLOCK ? 2 : 0)];
}

std::vector<int> terrain_sprites(const ArtLibrary &art, bool foreground, const std::vector<int> &used,
                                 const std::vector<int> &spare)
{
    std::vector<int> out;
    std::vector<const Art *> added;

    /* the game's own scenery has names too, but it is no news: it stays where the map's use puts it */
    for (const Art &a : art.entries) {
        if (a.first >= FIRST_NEW_SPRITE && (a.kind == ArtKind::Floor || a.kind == ArtKind::Wall)) {
            added.push_back(&a);
        }
    }
    std::ranges::sort(added, std::greater(), &Art::first);
    for (const Art *a : added) {
        for (int k = 0; a->kind == (foreground ? ArtKind::Wall : ArtKind::Floor) && k < a->count;
             k += foreground ? 2 : 1) {
            out.push_back(a->first + k);
        }
    }
    const std::vector<int> first = out;

    for (const int nr : used) {
        if (std::ranges::find(first, nr) == first.end()) {
            out.push_back(nr);
        }
    }
    for (const int nr : spare) {
        if (std::ranges::none_of(added, [nr](const Art *a) { return a->has(nr); })) {
            out.push_back(nr);
        }
    }
    return out;
}
