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
        err = file + ": not a PNG picture I can read";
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
        err = "a sheet is 1 to 400 cells";
        return out;
    }
    SDL_Surface *sheet = read_picture(file, err);

    if (!sheet) {
        return out;
    }
    if (sheet->w % cols || sheet->h % rows) {
        err = "the picture is " + std::to_string(sheet->w) + " x " + std::to_string(sheet->h) +
              ": it does not divide into " + std::to_string(cols) + " x " + std::to_string(rows) + " equal cells";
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
            err = "the pack has no picture " + std::to_string(nr);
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

/* the pictures under the wanted numbers and `art` in the library, all or nothing; its first number, or -1 */
static int add_entry(SpriteFiles &files, ArtLibrary &library, const std::string &gfx, const Art &art,
                     const std::vector<SDL_Surface *> &pics, const std::vector<int> &wanted, std::string &err)
{
    std::vector<int> made;

    if (!files.import_surfaces(pics, wanted, made, err)) {
        return -1;
    }
    library.entries.push_back(art);
    files.hold(art.first, art.count);
    if (!library.save(gfx, err)) {
        std::error_code ec;

        library.entries.pop_back();
        for (int nr : made) {
            fs::remove(files.path(nr), ec);
            files.forget(nr);
        }
        return -1;
    }
    return art.first;
}

int add_art(SpriteFiles &files, ArtLibrary &library, const std::string &gfx, Art art,
            const std::vector<SDL_Surface *> &pics, std::string &err)
{
    if (pics.empty() || art.name.empty()) {
        err = pics.empty() ? "there are no pictures" : "it needs a name";
        return -1;
    }
    art.count = (int)pics.size();
    art.first = files.next_run(art.count);
    if (art.first < 0) {
        err = "there is no run of " + std::to_string(art.count) + " free sprite numbers left";
        return -1;
    }
    std::vector<int> wanted;

    for (int i = 0; i < art.count; i++) {
        wanted.push_back(art.first + i);
    }
    return add_entry(files, library, gfx, art, pics, wanted, err);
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
            err = "two files are picture " + std::to_string(offset) + ": " + out[offset] + " and " + n.second;
            return {};
        }
    }
    if (out.empty()) {
        err = "no file is named by a picture's number";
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
        err = "the pack has no character at " + std::to_string(first);
    }
    return out;
}

int add_character(SpriteFiles &files, ArtLibrary &library, const std::string &gfx, const std::string &name,
                  const std::map<int, SDL_Surface *> &pics, std::string &err)
{
    Art art;
    std::vector<SDL_Surface *> list;
    std::vector<int> wanted;

    for (int offset : character_offsets()) {
        if (pics.count(offset)) {
            list.push_back(pics.at(offset));
        }
    }
    if (list.empty()) {
        err = "there are no pictures";
        return -1;
    }
    art.name = name;
    art.kind = ArtKind::Character;
    art.count = CHARACTER_BLOCK;
    art.first = files.next_block(CHARACTER_BLOCK);
    if (name.empty() || art.first < 0) {
        err = name.empty() ? "it needs a name" : "there is no free block of numbers for another character";
        return -1;
    }
    for (int offset : character_offsets()) {
        if (pics.count(offset)) {
            wanted.push_back(art.first + offset);
        }
    }
    return add_entry(files, library, gfx, art, list, wanted, err);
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
        err = "there are no pictures of that character";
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

bool remove_art(SpriteFiles &files, ArtLibrary &library, const std::string &gfx, size_t index, std::string &err)
{
    const Art art = library.entries.at(index);
    const fs::path bin = fs::path(gfx) / ".removed";
    std::vector<std::pair<fs::path, fs::path>> moved;
    std::error_code ec;
    auto put_back = [&]() {
        std::error_code ignored;

        for (const auto &m : moved) {
            fs::rename(m.second, m.first, ignored);
        }
    };

    fs::create_directories(bin, ec);
    for (int nr = art.first; nr < art.first + art.count && !ec; nr++) {
        if (files.has_file(nr)) {
            const fs::path from = files.path(nr), to = bin / from.filename();

            fs::rename(from, to, ec);
            if (!ec) {
                moved.push_back({from, to});
            }
        }
    }
    if (ec) {
        err = bin.string() + ": " + ec.message();
        put_back();
        return false;
    }
    library.entries.erase(library.entries.begin() + (std::ptrdiff_t)index);
    if (!library.save(gfx, err)) {
        library.entries.insert(library.entries.begin() + (std::ptrdiff_t)index, art);
        put_back();
        return false;
    }
    for (int nr = art.first; nr < art.first + art.count; nr++) {
        files.forget(nr);
    }
    return true;
}
