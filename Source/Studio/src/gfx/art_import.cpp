/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "gfx/art_import.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include "Common/pictures.h"
#include "Common/sprite_change.h"
#include "gfx/art_fit.h"
#include "gfx/legacy_pack.h"
#include "world/anim.h"

namespace fs = std::filesystem;

namespace {

SDL_Surface *read_picture(const std::string &file, std::string &err)
{
    SDL_Surface *s = SDL_LoadPNG(file.c_str());
    SDL_Surface *c = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32) : nullptr;

    SDL_DestroySurface(s);
    if (!c) {
        err = file + ": cannot be read as a PNG picture";
    }
    return c;
}

} // namespace

std::vector<SDL_Surface *> read_pictures(const std::vector<std::string> &files, std::string &err)
{
    std::vector<SDL_Surface *> out;

    for (const std::string &f : files) {
        SDL_Surface *s = read_picture(f, err);

        if (!s) {
            free_frames(out);
            break;
        }
        out.push_back(s);
    }
    return out;
}

std::vector<std::string> folder_pictures(const std::string &folder)
{
    std::vector<std::string> out;
    std::error_code ec;

    for (const auto &e : fs::directory_iterator(folder, ec)) {
        std::string ext = e.path().extension().string();

        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        if (ext == ".png") {
            out.push_back(e.path().string());
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<SDL_Surface *> read_sheet(const std::string &file, int cols, int rows, std::string &err)
{
    std::vector<SDL_Surface *> out;

    if (cols < 1 || rows < 1 || cols * rows > 400) {
        err = "A sheet must have 1 to 400 cells.";
        return out;
    }
    SDL_Surface *sheet = read_picture(file, err);

    if (!sheet) {
        return out;
    }
    if (sheet->w % cols || sheet->h % rows) {
        err = "The picture is " + std::to_string(sheet->w) + " x " + std::to_string(sheet->h) +
              " and does not divide into " + std::to_string(cols) + " x " + std::to_string(rows) + " equal cells.";
        SDL_DestroySurface(sheet);
        return out;
    }
    const int w = sheet->w / cols, h = sheet->h / rows;

    SDL_SetSurfaceBlendMode(sheet, SDL_BLENDMODE_NONE);
    for (int i = 0; i < cols * rows; i++) {
        SDL_Surface *cell = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
        const SDL_Rect from = {(i % cols) * w, (i / cols) * h, w, h};

        if (!cell || !SDL_BlitSurface(sheet, &from, cell, nullptr)) {
            err = SDL_GetError();
            SDL_DestroySurface(cell);
            free_frames(out);
            break;
        }
        bool empty = true;

        for (int y = 0; y < h && empty; y++) {
            const unsigned char *row = (const unsigned char *)cell->pixels + (size_t)y * (size_t)cell->pitch;

            for (int x = 0; x < w && empty; x++) {
                empty = row[x * 4 + 3] == 0;
            }
        }
        if (empty) {
            SDL_DestroySurface(cell);
        } else {
            out.push_back(cell);
        }
    }
    SDL_DestroySurface(sheet);
    return out;
}

std::vector<SDL_Surface *> read_pack(const std::string &folder, int first, int count, std::string &err)
{
    std::vector<SDL_Surface *> out;
    LegacyPack pack;

    if (!pack.open(folder, err)) {
        return out;
    }
    for (int nr = first; nr < first + count; nr++) {
        const auto e = std::find_if(pack.entries().begin(), pack.entries().end(),
                                    [nr](const PackEntry &p) { return p.number == nr; });
        SDL_Surface *s = nullptr;

        if (e == pack.entries().end()) {
            err = "The pack has no picture " + std::to_string(nr);
        } else {
            s = pack.load(*e, err);
        }
        if (!s) {
            free_frames(out);
            break;
        }
        out.push_back(s);
    }
    return out;
}

namespace {

bool is_door(ArtForm form)
{
    return form == ArtForm::DoorX || form == ArtForm::DoorY;
}

/* what the asset says of one of its pictures; a shut door is one of them only */
SpriteFacts facts_of(const Art &art, SpriteFacts facts, bool is_shut)
{
    facts.blocks = art.blocks;
    facts.light = art.light;
    if (!is_shut && is_door(art.light.form)) {
        facts.light.form = ArtForm::Thing;
    }
    if (art.kind == ArtKind::Character) {
        facts.title = art.name;
    }
    return facts;
}

struct PartFacts {
    std::string part; /* picture_part() */
    SpriteFacts facts;
};

/* the lines that say this of the sprite's pictures: once for all of them if that is enough, else for a part, else for one */
TomlTable lines_saying(NamedSprite sprite, const std::vector<PartFacts> &pictures)
{
    std::set<std::string> said;

    for (const PartFacts &p : pictures) {
        for (const std::string &of : {std::string(), p.part.substr(0, p.part.find('.')), p.part}) {
            if (said.insert(of).second) {
                sprite.own = with_facts(sprite, of, p.facts);
            }
        }
    }
    return sprite.own;
}

/* what the new asset's pictures are called, in the order of their numbers: a wall and its lowered one (or each a wall), at
   rest and in use, an animation's one after the other */
std::vector<std::string> names_for(const SpriteBook &book, const Art &art, const std::string &wanted, int count,
                                   int each_wall)
{
    std::vector<std::string> out;

    for (int i = 0; i < count; i++) {
        const std::string number = std::to_string(i + 1);

        if (art.kind == ArtKind::Wall) {
            const std::string which = count > each_wall ? "_" + std::to_string(i / each_wall + 1) : "";

            out.push_back(free_sprite_name(book, wanted + which) + (i % each_wall ? ".low" : ""));
        } else if (art.status == ART_PAIR) {
            out.push_back(free_sprite_name(book, wanted) + (i ? ".active" : ""));
        } else {
            out.push_back(free_sprite_name(book, wanted) + (count > 1 ? "." + number : ""));
        }
    }
    return out;
}

/* the asset's sprite */
const NamedSprite &sprite_of(const SpriteFiles &files, const Art &art)
{
    const SpriteBook &book = files.sprites().book();

    return book.sprites()[(size_t)files.sprites().picture(art.first)->sprite];
}

} // namespace

int add_art(SpriteFiles &files, ArtLibrary &library, const Art &art, const std::vector<SDL_Surface *> &pics,
            std::string &err, int each_wall)
{
    const std::string wanted = sprite_path(art_folder(art.kind), art.name);
    const int count = (int)pics.size(), first = files.next_run(count);
    std::map<std::string, std::vector<PartFacts>> facts;
    NewSprites made;

    if (pics.empty() || wanted.empty()) {
        err = pics.empty() ? "There are no pictures." : "Enter a name.";
        return -1;
    }
    if (first < 0) {
        err = "There is no run of " + std::to_string(count) + " free sprite numbers left.";
        return -1;
    }
    const std::vector<std::string> names = names_for(files.sprites().book(), art, wanted, count, each_wall);

    for (int i = 0; i < count; i++) {
        const std::string &name = names[(size_t)i], part = picture_part(name);

        made.pictures[name] = pics[(size_t)i];
        made.numbers[first + i] = name;
        if (!is_low_part(part)) {
            facts[name.substr(0, name.find('.'))].push_back(
                    {part, facts_of(art, {.plays = std::max(art.status, 0)}, i == 0)});
        }
    }
    for (const auto &[sprite, pictures] : facts) {
        NamedSprite one;

        one.name = sprite;
        made.facts[sprite] = lines_saying(one, pictures);
    }
    if (!files.add(made, err)) {
        return -1;
    }
    library.read(files.sprites());
    return first;
}

bool add_things(SpriteFiles &files, const std::vector<Import> &things, std::vector<int> &made, std::string &err)
{
    const NumberedSprites &there = files.sprites();
    NewSprites all;
    std::set<std::string> given;

    made.clear();
    for (const Import &one : things) {
        const bool names_folder = one.name.starts_with("things/") || one.name.starts_with("items/");
        const size_t slash = names_folder ? one.name.find('/') + 1 : 0;
        const std::string wanted = sprite_path(names_folder ? one.name.substr(0, slash) : art_folder(ArtKind::Object),
                                               one.name.substr(slash));
        const auto is_free = [&](int nr) {
            return nr > 0 && nr <= ITEM_SPRITE_MAX && !there.taken(nr) && !all.numbers.contains(nr);
        };
        const int number = is_free(one.wanted) ? one.wanted : free_run(1, [&](int nr) { return !is_free(nr); });

        if (wanted.empty() || number < 0) {
            err = wanted.empty() ? "Enter a name." : "There are no free sprite numbers left.";
            return false;
        }
        std::string name = free_sprite_name(there.book(), wanted);

        for (int n = 2; given.contains(name); n++) { /* two of them have the same name */
            name = free_sprite_name(there.book(), wanted + "_" + std::to_string(n));
        }
        given.insert(name);
        all.pictures[name] = one.picture;
        all.numbers[number] = name;
        made.push_back(number);
    }
    if (things.empty() || !files.add(all, err)) {
        err = things.empty() ? "There are no pictures." : err;
        made.clear();
        return false;
    }
    return true;
}

std::map<int, std::string> offset_files(const std::vector<std::string> &files, std::string &err)
{
    const std::vector<int> &offsets = character_offsets();
    std::vector<std::pair<int, std::string>> numbered;
    std::map<int, std::string> out;

    for (const std::string &f : files) {
        const std::string stem = fs::path(f).stem().string();
        size_t end = stem.size();

        while (end && !std::isdigit((unsigned char)stem[end - 1])) {
            end--;
        }
        size_t at = end;

        while (at && std::isdigit((unsigned char)stem[at - 1])) {
            at--;
        }
        if (at < end && end - at <= 6) {
            numbered.push_back({std::stoi(stem.substr(at, end - at)), f});
        }
    }
    int least = 1000000;

    for (const auto &n : numbered) {
        least = std::min(least, n.first);
    }
    int base = 0;

    if (least > offsets.back()) {
        const int set = least - (least - CHARACTER_SET_FIRST) % CHARACTER_BLOCK;

        base = least >= CHARACTER_SET_FIRST && least - set <= offsets.back() ? set : least;
    }

    for (const auto &n : numbered) {
        const int offset = n.first - base;

        if (!std::binary_search(offsets.begin(), offsets.end(), offset)) {
            continue;
        }
        if (!out.insert({offset, n.second}).second) {
            err = "Two files are picture " + std::to_string(offset) + ": " + out[offset] + " and " + n.second;
            return {};
        }
    }
    if (out.empty()) {
        err = "No file name has a picture number.";
    }
    return out;
}

std::map<int, SDL_Surface *> read_pack_character(const std::string &folder, int first, std::string &err)
{
    std::map<int, SDL_Surface *> out;
    LegacyPack pack;

    if (!pack.open(folder, err)) {
        return out;
    }
    const std::vector<int> &offsets = character_offsets();

    for (const PackEntry &e : pack.entries()) {
        const int offset = e.number - first;

        if (!std::binary_search(offsets.begin(), offsets.end(), offset) || out.count(offset)) {
            continue;
        }
        if (SDL_Surface *s = pack.load(e, err)) {
            out[offset] = s;
        }
    }
    if (out.empty() && err.empty()) {
        err = "The pack has no character at " + std::to_string(first);
    }
    return out;
}

int add_character(SpriteFiles &files, ArtLibrary &library, const std::string &name,
                  const std::map<int, SDL_Surface *> &pics, std::string &err)
{
    const std::string word = sprite_word(name);
    const int first = files.next_character();
    NewSprites made;

    if (word.empty() || first < 0) {
        err = word.empty() ? "Enter a name." : "There is no free block of numbers for another character.";
        return -1;
    }
    NamedSprite sprite;

    sprite.name = free_sprite_name(files.sprites().book(), art_folder(ArtKind::Character) + word);
    for (const auto &[offset, picture] : pics) {
        std::string file = character_place_name(offset);
        const int facing = offset / 8 * 8; /* of standing: one picture, or eight if it moves */
        const bool moves =
                offset < 64 &&
                std::ranges::any_of(pics, [facing](const auto &p) { return p.first > facing && p.first < facing + 8; });

        if (offset < 64 && !moves) {
            file.resize(file.rfind('.'));
        }
        if (!file.empty()) {
            made.pictures[sprite.name + "/" + file] = picture;
        }
    }
    if (made.pictures.empty()) {
        err = "There are no pictures.";
        return -1;
    }
    made.numbers[first] = sprite.name;
    made.facts[sprite.name] = with_facts(sprite, "", {.title = name});
    if (!files.add(made, err)) {
        return -1;
    }
    library.read(files.sprites());
    return first;
}

int export_character(const SpriteFiles &files, int first, const std::string &folder, std::string &err)
{
    std::vector<std::pair<std::string, fs::path>> copies;
    std::error_code ec;

    for (int offset : character_offsets()) {
        if (files.has_file(first + offset)) {
            char name[16];

            snprintf(name, sizeof(name), "%03d.png", offset);
            copies.push_back({files.path(first + offset), fs::path(folder) / name});
            if (fs::exists(copies.back().second, ec)) {
                err = copies.back().second.string() + ": already exists";
                return -1;
            }
        }
    }
    if (copies.empty()) {
        err = "There are no pictures of this character.";
        return -1;
    }
    fs::create_directories(folder, ec);
    for (const auto &c : copies) {
        if (!fs::copy_file(c.first, c.second, ec)) {
            err = c.second.string() + ": " + ec.message();
            return -1;
        }
    }
    return (int)copies.size();
}

bool save_art(SpriteFiles &files, ArtLibrary &library, const Art &art, int shown, std::string &err)
{
    const SpriteBook &book = files.sprites().book();
    const NamedSprite &sprite = sprite_of(files, art);
    const SpritePicture *const looked_at = files.sprites().picture(shown);
    std::set<const SpritePicture *> its;
    std::vector<PartFacts> pictures;

    for (int nr = art.first; nr < art.first + art.count; nr++) {
        its.insert(files.sprites().picture(nr));
    }
    for (int i = sprite.first; i < sprite.first + sprite.count; i++) {
        const SpritePicture &p = book.pictures()[(size_t)i];
        const std::string part = picture_part(p.name);
        const bool changes = its.contains(&p) && p.facts == looked_at->facts;

        if (!is_low_part(part)) {
            /* the one that stands for the sprite says what is so for all of them */
            pictures.insert(i == book.find(sprite.name) ? pictures.begin() : pictures.end(),
                            {part, changes ? facts_of(art, p.facts, &p == looked_at) : p.facts});
        }
    }
    const bool saved = files.say(sprite.name, lines_saying(sprite, pictures), err);

    library.read(files.sprites());
    return saved;
}

bool new_art_name(const Art &art, const std::string &typed, std::string &name, std::string &err)
{
    name = art.sprite;
    if (art.kind == ArtKind::Character) {
        return true;
    }
    const std::string kind = art.sprite.substr(0, art.sprite.find('/') + 1);
    const std::string to = sprite_path(kind, typed.starts_with(kind) ? typed.substr(kind.size()) : typed);

    if (to.empty()) {
        err = "Enter a name.";
        return false;
    }
    if (to != art.sprite && std::ranges::any_of(PICTURE_NAMES, [&art](const char *picture) {
            return is_picture_of(picture, art.sprite);
        })) {
        err = "The game itself draws " + art.sprite + " by this name. It cannot be renamed.";
        return false;
    }
    name = to;
    return true;
}

bool rename_art(SpriteFiles &files, ArtLibrary &library, const Art &art, const std::string &typed, std::string &err)
{
    if (art.kind == ArtKind::Character) {
        Art now = art;

        now.name = typed;
        return save_art(files, library, now, now.first, err);
    }
    std::string to;

    if (!new_art_name(art, typed, to, err)) {
        return false;
    }
    if (to != art.sprite && !files.rename(art.sprite, to, err)) {
        return false;
    }
    library.read(files.sprites());
    return true;
}

bool remove_art(SpriteFiles &files, ArtLibrary &library, const Art &art, std::string &err)
{
    if (!files.remove(art.sprite, err)) {
        return false;
    }
    library.read(files.sprites());
    return true;
}
