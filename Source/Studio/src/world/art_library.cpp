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
constexpr KindFolder FOLDERS[] = {{ArtKind::Object, "things/"},    {ArtKind::Object, "items/"},
                                  {ArtKind::Floor, "ground/"},     {ArtKind::Wall, "scenery/"},
                                  {ArtKind::Screen, "icons/"},     {ArtKind::Screen, "effects/"},
                                  {ArtKind::Screen, "interface/"}, {ArtKind::Character, "characters/"}};

/* whether it is one of a row: "lit.2" */
bool has_number(const std::string &part)
{
    const std::string last = part.substr(part.rfind('.') + 1);

    return !last.empty() && last.find_first_not_of("0123456789") == std::string::npos;
}

Art asset(const NumberedSprites &sprites, const KindFolder &of, const NamedSprite &sprite)
{
    const std::vector<SpritePicture> &pictures = sprites.book().pictures();
    const SpritePicture &shown = pictures[(size_t)sprite.first];
    Art a;

    for (int i = sprite.first; i < sprite.first + sprite.count; i++) {
        const std::string &name = pictures[(size_t)i].name;

        if (const int number = sprites.number_of(name)) {
            a.numbers.push_back(number);
            a.lowered += i > sprite.first && is_low_part(picture_part(name));
        }
    }
    for (int place = 1; place < (int)sprite.set.size(); place++) {
        a.numbers.push_back(a.first() + place);
    }
    a.kind = of.kind;
    a.sprite = sprite.name;
    a.name = a.kind == ArtKind::Character && !shown.facts.title.empty()
                     ? shown.facts.title
                     : sprite.name.substr(std::string(of.folder).size());
    a.blocks = shown.facts.blocks;
    a.light = shown.facts.light;
    a.figure = shown.facts.figure;
    if (a.kind == ArtKind::Object) {
        a.status = shown.facts.plays                                                               ? shown.facts.plays
                   : a.upright() == 2 && !has_number(picture_part(shown.name)) && a.figure.empty() ? ART_PAIR
                                                                                                   : 0;
    }
    return a;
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
    entries.clear();
    for (const NamedSprite &sprite : sprites.book().sprites()) {
        const auto of = std::ranges::find_if(
                FOLDERS, [&sprite](const KindFolder &f) { return sprite.name.starts_with(f.folder); });

        if (of != std::end(FOLDERS)) {
            entries.push_back(asset(sprites, *of, sprite));
        }
    }
    std::erase_if(entries, [](const Art &a) { return a.numbers.empty(); });
    std::ranges::stable_sort(entries, {}, [](const Art &a) { return lower_text(a.name); });
}

const Art *ArtLibrary::at(int nr) const
{
    for (const Art &a : entries) {
        if (std::ranges::find(a.numbers, nr) != a.numbers.end()) {
            return &a;
        }
    }
    return nullptr;
}

std::vector<Scenery> scenery(const ArtLibrary &art, const std::string &want)
{
    std::vector<Scenery> out;

    for (size_t i = 0; i < art.entries.size(); i++) {
        const Art &a = art.entries[i];

        for (int k = 0; a.kind == ArtKind::Wall && k < a.upright(); k++) {
            const int sprite = a.numbers[(size_t)k];
            const std::string name = a.upright() > 1 ? a.name + " " + std::to_string(k + 1) : a.name;

            if (has_words(search_text(name), want)) {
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
