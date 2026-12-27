/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/sprite_shelf.h"

#include <algorithm>
#include "world/art_library.h"
#include "world/text_search.h"

namespace {

bool lies_in(const std::string &folder, const std::string &in)
{
    return folder.starts_with(in) && (folder.size() == in.size() || folder[in.size()] == '/');
}

} // namespace

void SpriteShelf::note_uses(const MapData &map)
{
    used.clear();
    const auto by_item = [this](const TomlTable &t) {
        if (const TomlValue *const s = toml_find(t, "sprite")) {
            for (const TomlValue &one : s->array) {
                used.insert((int)one.integer);
            }
        }
    };
    int last = 0; /* most tiles have the sprite of the one before them */

    for (const Tile &t : map.tiles) {
        for (const int nr : {(int)t.sprite, (int)t.fsprite, (int)t.decor}) {
            if (nr && nr != last) {
                used.insert(last = nr);
            }
        }
    }
    for (const PlacedItem &it : map.items) {
        by_item(it.table);
    }
    for (const ItemTemplate &it : map.item_templates) {
        by_item(it.table);
    }
}

void SpriteShelf::read(const NumberedSprites &sprites, const SpriteNames &called)
{
    const std::vector<SpritePicture> &all = sprites.book().pictures();
    std::vector<bool> is_later(all.size());

    for (const SpritePicture &p : all) {
        if (p.next >= 0) {
            is_later[(size_t)p.next] = true;
        }
    }
    pictures.clear();
    for (size_t i = 0; i < all.size(); i++) {
        const std::string &name = all[i].name;
        const int nr = sprites.number_of(name);

        if (nr && !sprites.is_character(nr)) {
            pictures.push_back({nr, name.substr(0, name.rfind('/')), search_text(name + " " + called.of(nr)),
                                is_later[i] || is_low_part(picture_part(name))});
        }
    }
}

std::vector<int> SpriteShelf::in(Tops tops, const std::string &folder, bool every) const
{
    std::vector<int> out;

    for (const char *const top : tops) {
        for (const Picture &p : pictures) {
            if (lies_in(p.folder, top) && (folder.empty() || lies_in(p.folder, folder)) &&
                (every || !p.is_part || used.contains(p.number))) {
                out.push_back(p.number);
            }
        }
    }
    return out;
}

std::vector<int> SpriteShelf::found(Tops tops, const std::string &typed, bool every) const
{
    std::set<int> with;
    std::vector<int> out = in(tops, "", every);

    for (const Picture &p : pictures) {
        if (has_words(p.text, typed)) {
            with.insert(p.number);
        }
    }
    std::erase_if(out, [&with](int nr) { return !with.contains(nr); });
    return out;
}

std::vector<ShelfFolder> SpriteShelf::folders(Tops tops, bool every) const
{
    std::vector<ShelfFolder> out;

    for (const char *const top : tops) {
        std::set<std::string> names;

        for (const Picture &p : pictures) {
            for (size_t end = lies_in(p.folder, top) ? p.folder.size() : 0; end && end != std::string::npos;
                 end = p.folder.rfind('/', end - 1)) {
                names.insert(p.folder.substr(0, end));
            }
        }
        for (const std::string &name : names) {
            if (const int n = (int)in(tops, name, every).size()) {
                out.push_back({name, n});
            }
        }
    }
    return out;
}

std::string SpriteShelf::folder_of(int nr) const
{
    const auto at = std::ranges::find(pictures, nr, &Picture::number);

    return at == pictures.end() ? "" : at->folder;
}
