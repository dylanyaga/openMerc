/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "gfx/art_update.h"

#include <algorithm>
#include <set>
#include "Common/quote.h"
#include "Common/sprite_change.h"
#include "gfx/art_fit.h"
#include "gfx/art_import.h"

namespace {

/* The file of a character's own for the picture at a place, without .png. "": it has one picture for each direction it
   stands in, and no place for more. */
std::string own_file(const NamedSprite &character, int place)
{
    const std::string &has = character.set[(size_t)place];

    if (has.empty()) {
        return place < 64 && place % 8 ? "" : character.name + "/" + character_place_name(place);
    }
    return character.name + has.substr(has.find('/', has.find('/') + 1)); /* characters/BASE/walk/up.1 */
}

/* the pictures by the files they go to, as they are to be written; empty with the reason. `cut`: those made here */
std::map<std::string, SDL_Surface *> by_file(const SpriteFiles &files, const Art &art,
                                             const std::map<int, SDL_Surface *> &pictures,
                                             std::vector<SDL_Surface *> &cut, std::string &err)
{
    std::map<std::string, SDL_Surface *> out;

    for (const auto &[number, picture] : pictures) {
        SDL_Surface *made = picture;
        std::string file;

        if (art.kind == ArtKind::Character) {
            file = own_file(sprite_of(files, art), number - art.first());
        } else if (const SpritePicture *const old = files.sprites().picture(number)) {
            file = old->name;
        }
        if (file.empty()) {
            err = "Picture " + std::to_string(number - art.first()) +
                  " has no place: this character has one picture for each direction it stands in.";
            return {};
        }
        if (art.kind == ArtKind::Floor) {
            made = floor_tile(picture, err);
            if (!made) {
                return {};
            }
            cut.push_back(made);
        }
        out[file] = made;
    }
    return out;
}

} // namespace

bool replace_pictures(SpriteFiles &files, ArtLibrary &library, const Art &art,
                      const std::map<int, SDL_Surface *> &pictures, std::vector<int> &others, std::string &err)
{
    std::vector<SDL_Surface *> cut;
    const std::map<std::string, SDL_Surface *> made = by_file(files, art, pictures, cut, err);
    const std::vector<int> before = files.all();
    const bool good = !made.empty() && files.replace(made, err);

    free_frames(cut);
    others.clear();
    if (good) {
        library.read(files.sprites());
        std::ranges::copy_if(before, std::back_inserter(others),
                             [&](int nr) { return !files.has_file(nr) || made.contains(files.sprites().file(nr)); });
        std::ranges::copy_if(files.all(), std::back_inserter(others),
                             [&](int nr) { return !std::ranges::binary_search(before, nr); });
    }
    return good;
}

std::map<int, std::string> numbered_files(const Art &character, const std::vector<std::string> &files, std::string &err)
{
    std::map<int, std::string> out;

    for (const auto &[offset, file] : offset_files(files, err)) {
        out[character.first() + offset] = file;
    }
    return out;
}

std::string variant_name(const SpriteFiles &files, const Art &art)
{
    const SpriteBook &book = files.sprites().book();
    const bool is_character = art.kind == ArtKind::Character;
    std::string name = is_character ? art.name + " 2" : free_sprite_name(book, art.sprite);

    if (!is_character) {
        return name.substr(name.find('/') + 1);
    }
    for (int n = 3;
         free_sprite_name(book, art_folder(art.kind) + sprite_word(name)) != art_folder(art.kind) + sprite_word(name);
         n++) {
        name = art.name + " " + std::to_string(n);
    }
    return name;
}

int add_variant(SpriteFiles &files, ArtLibrary &library, const Art &art, const std::string &typed, std::string &err)
{
    const bool is_character = art.kind == ArtKind::Character;
    const std::string kind = art.sprite.substr(0, art.sprite.find('/') + 1);
    const std::string name = sprite_path(kind, is_character              ? sprite_word(typed)
                                               : typed.starts_with(kind) ? typed.substr(kind.size())
                                                                         : typed);
    std::vector<std::string> pictures; /* those of the base that have a number, in their order */

    if (name.empty()) {
        err = "Enter a name.";
        return -1;
    }
    if (free_sprite_name(files.sprites().book(), name) != name) {
        err = "There is already a sprite " + name + ".";
        return -1;
    }
    for (const auto &[number, picture] : files.sprites().names()) {
        if (is_picture_of(picture, art.sprite)) {
            pictures.push_back(picture);
        }
    }
    const int first = is_character ? files.next_character() : files.next_run((int)pictures.size());

    if (first < 0) {
        err = is_character ? "There is no free block of numbers for another character."
                           : "There is no room for " + std::to_string(pictures.size()) + " more pictures.";
        return -1;
    }
    NewSprites made;

    if (!toml_parse("variant_of = " + toml_quote(art.sprite) + "\n" +
                            (is_character ? "title = " + toml_quote(typed) + "\n" : ""),
                    made.facts[name], err)) {
        return -1;
    }
    for (size_t i = 0; i < pictures.size(); i++) {
        made.numbers[first + (int)i] = name + pictures[i].substr(art.sprite.size());
    }
    if (!files.add(made, err)) {
        return -1;
    }
    library.read(files.sprites());
    return first;
}
