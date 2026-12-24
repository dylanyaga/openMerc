/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/in_game.h"

#include <algorithm>
#include <filesystem>
#include <vector>

#include "Common/art_text.h"
#include "Common/sprite_numbers.h"

namespace fs = std::filesystem;

namespace {

/* the sets a new character can have, the first one first */
std::vector<int> free_sets(const std::string &graphics, const std::vector<Art> &art)
{
    std::vector<bool> taken(CLIENT_SPRITE_MAX + 1);
    std::error_code ec;

    for (const auto &file : fs::directory_iterator(graphics, ec)) {
        const int number = sprite_number(file.path().filename().string());

        if (number <= CLIENT_SPRITE_MAX) {
            taken[(size_t)number] = true;
        }
    }
    for (const Art &a : art) {
        for (int number = a.first; number < a.first + a.count && number <= CLIENT_SPRITE_MAX; number++) {
            taken[(size_t)number] = true;
        }
    }
    return free_character_sets([&taken](int number) { return taken[(size_t)number]; });
}

const Art *entry_of(const std::vector<Art> &art, const std::string &figure)
{
    const auto at = std::ranges::find(art, figure, &Art::figure);

    return at == art.end() ? nullptr : &*at;
}

} // namespace

bool find_in_game(const std::string &graphics, const std::string &figure, InGame &out, std::string &err)
{
    std::vector<Art> art;

    if (!load_art(graphics, art, err)) {
        return false;
    }
    const Art *entry = entry_of(art, figure);

    out = {.first = entry ? entry->first : 0,
           .name = entry ? entry->name : "",
           .places = (int)free_sets(graphics, art).size()};
    return true;
}

bool put_in_game(const PictureSet &pictures, const std::string &graphics, const std::string &figure,
                 const std::string &name, InGame &out, std::string &err)
{
    std::vector<Art> art; /* as it is now: Studio may have changed it */
    std::vector<std::pair<fs::path, fs::path>> files;
    std::error_code ec;
    size_t placed = 0;

    if (!load_art(graphics, art, err)) {
        return false;
    }
    const Art *entry = entry_of(art, figure);
    const bool is_new = !entry;

    if (is_new) {
        const std::vector<int> free = free_sets(graphics, art);

        if (free.empty()) {
            err = "the game has no room for another character";
            return false;
        }
        art.push_back({.name = name,
                       .kind = ArtKind::Character,
                       .first = free[0],
                       .count = CHARACTER_BLOCK,
                       .figure = figure});
        entry = &art.back();
    }
    const auto take_back = [&] {
        for (size_t i = 0; i < files.size(); i++) {
            if (i >= placed) {
                fs::remove(files[i].first, ec);
            } else if (is_new) {
                fs::remove(files[i].second, ec);
            }
        }
    };

    for (const auto &[offset, picture] : pictures) {
        const fs::path file = fs::path(graphics) / sprite_file(entry->first + offset);

        files.push_back({file.string() + ".tmp", file});
        if (!save_png(picture, files.back().first.string(), err)) {
            take_back();
            return false;
        }
    }
    for (const auto &[made, file] : files) {
        std::error_code failed;

        fs::rename(made, file, failed);
        if (failed) {
            err = file.string() + ": " + failed.message();
            if (!is_new) {
                err += " (" + std::to_string(placed) + " of " + std::to_string(files.size()) + " pictures are new)";
            }
            take_back();
            return false;
        }
        placed++;
    }
    /* last, and also if it says nothing new: Studio looks at the pictures again when this file is written */
    if (!save_art(graphics, art, err)) {
        if (is_new) {
            take_back();
        }
        return false;
    }
    out = {.first = entry->first, .name = entry->name, .places = (int)free_sets(graphics, art).size()};
    return true;
}
