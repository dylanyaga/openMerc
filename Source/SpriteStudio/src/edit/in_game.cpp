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
#include <iterator>

#include "Common/sprite_numbers.h"

namespace fs = std::filesystem;

namespace {

/* what an entry of the list is for each CastAs, and the offset of its first picture among all we draw */
struct Entry {
    ArtKind kind;
    int count, first_offset;
    ArtLight light;
};
constexpr Entry ENTRIES[] = {{ArtKind::Character, CHARACTER_BLOCK, 0, {}},
                             /* his feet are a little nearer to us than the middle of the tile */
                             {ArtKind::Object, (int)std::size(CHAINED_FACINGS), FIRST_CHAINED, {.stand_y = 1}}};

/* the first numbers a new one can have, the best one first */
std::vector<int> free_places(const std::string &graphics, const std::vector<Art> &art, CastAs as)
{
    std::vector<bool> taken(CLIENT_SPRITE_MAX + 1);
    std::error_code ec;
    const auto is_taken = [&taken](int number) {
        return taken[(size_t)number];
    };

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
    if (as == CastAs::Character) {
        return free_character_sets(is_taken);
    }
    const int first = free_run(ENTRIES[(int)as].count, is_taken);

    return first < 0 ? std::vector<int>() : std::vector<int>{first};
}

const Art *entry_of(const std::vector<Art> &art, const std::string &figure, CastAs as)
{
    const auto at = std::ranges::find_if(
            art, [&](const Art &a) { return a.figure == figure && a.kind == ENTRIES[(int)as].kind; });

    return at == art.end() ? nullptr : &*at;
}

/* Pictures on their way to the game: all are written beside the files they are to be first, so that a full disk costs
   nothing. */
class NewPictures {
  public:
    /* `replaces`: the files are there already */
    explicit NewPictures(bool replaces) : over_old(replaces)
    {}

    bool write(const Picture &picture, const fs::path &file, std::string &err)
    {
        files.push_back({file.string() + ".tmp", file});
        return save_png(picture, files.back().written.string(), err);
    }
    bool put_in_place(std::string &err)
    {
        for (const File &f : files) {
            std::error_code failed;

            fs::rename(f.written, f.final, failed);
            if (failed) {
                err = f.final.string() + ": " + failed.message();
                if (over_old) {
                    err += " (" + std::to_string(placed) + " of " + std::to_string(files.size()) +
                           " pictures were replaced)";
                }
                return false;
            }
            placed++;
        }
        return true;
    }
    /* removes what is there because of us; one that has replaced an old picture stays */
    void take_back()
    {
        std::error_code ec;

        for (size_t i = 0; i < files.size(); i++) {
            if (i >= placed) {
                fs::remove(files[i].written, ec);
            } else if (!over_old) {
                fs::remove(files[i].final, ec);
            }
        }
    }

  private:
    struct File {
        fs::path written, final;
    };

    bool over_old;
    std::vector<File> files;
    size_t placed = 0;
};

} // namespace

PictureSet draw_cast(const Figure &figure, const PoseSet &poses, CastAs as)
{
    return as == CastAs::Character ? draw_set(figure, poses) : draw_chained(figure, poses);
}

std::string cast_name(const Figure &figure, CastAs as)
{
    return figure.name + (as == CastAs::Character ? "" : " in chains");
}

std::vector<Art> characters_of_game(const std::string &graphics, std::string &err)
{
    std::vector<Art> art;

    load_art(graphics, art, err);
    std::erase_if(art, [](const Art &a) { return a.kind != ArtKind::Character; });
    std::ranges::sort(art, {}, &Art::first);
    return art;
}

bool find_in_game(const std::string &graphics, const std::string &figure, CastAs as, InGame &out, std::string &err)
{
    std::vector<Art> art;

    if (!load_art(graphics, art, err)) {
        return false;
    }
    const Art *entry = entry_of(art, figure, as);

    out = {.first = entry ? entry->first : 0,
           .name = entry ? entry->name : "",
           .places = (int)free_places(graphics, art, as).size()};
    return true;
}

bool put_in_game(const PictureSet &pictures, const std::string &graphics, const std::string &figure, CastAs as,
                 const std::string &name, InGame &out, std::string &err)
{
    const Entry &what = ENTRIES[(int)as];
    std::vector<Art> art; /* as it is now: Studio may have changed it */

    if (!load_art(graphics, art, err)) {
        return false;
    }
    const Art *entry = entry_of(art, figure, as);
    NewPictures files(entry != nullptr);

    if (!entry) {
        const std::vector<int> free = free_places(graphics, art, as);

        if (free.empty()) {
            err = as == CastAs::Character ? "The game has no room for another character."
                                          : "The game has no room for more pictures.";
            return false;
        }
        art.push_back({.name = name,
                       .kind = what.kind,
                       .first = free[0],
                       .count = what.count,
                       .light = what.light,
                       .figure = figure});
        entry = &art.back();
    }
    const bool written = std::ranges::all_of(pictures, [&](const auto &p) {
        const auto &[offset, picture] = p;

        return files.write(picture, fs::path(graphics) / sprite_file(entry->first + offset - what.first_offset), err);
    });

    /* the list last, and also if it says nothing new: Studio looks at the pictures again when this file is written */
    if (!written || !files.put_in_place(err) || !save_art(graphics, art, err)) {
        files.take_back();
        return false;
    }
    out = {.first = entry->first, .name = entry->name, .places = (int)free_places(graphics, art, as).size()};
    return true;
}
