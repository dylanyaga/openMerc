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
    std::vector<int> wanted, made;

    for (int i = 0; i < art.count; i++) {
        wanted.push_back(art.first + i);
    }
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
