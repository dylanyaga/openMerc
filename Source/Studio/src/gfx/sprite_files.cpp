/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "gfx/sprite_files.h"

#include <SDL3/SDL_surface.h>
#include <algorithm>
#include <utility>
#include "Common/sprite_change.h"
#include "gfx/art_fit.h"

namespace fs = std::filesystem;

SpriteFiles::Written SpriteFiles::look_at(const std::string &folder)
{
    const size_t above = folder.size() + 1;
    Written found;
    std::error_code ec;

    found.folders[""] = fs::last_write_time(folder, ec);
    for (fs::recursive_directory_iterator at(folder, ec), end; !ec && at != end; at.increment(ec)) {
        const fs::path &path = at->path();
        std::error_code gone;

        if (at->is_directory(gone)) {
            if (path.filename().string().starts_with(".")) {
                at.disable_recursion_pending();
            } else {
                found.folders[path.generic_string().substr(above)] = at->last_write_time(gone);
            }
        } else if (path.extension() == ".png" || path.extension() == ".toml") {
            found.files[path.generic_string().substr(above)] = at->last_write_time(gone);
        }
    }
    return found;
}

bool SpriteFiles::scan(const std::string &folder, std::string &err, const std::map<int, std::string> &known)
{
    const std::string path = folder.ends_with('/') ? folder.substr(0, folder.size() - 1) : folder;
    Written when = look_at(path); /* before it is read: a change meanwhile is seen then */
    std::map<int, std::string> had = numbers;
    NumberedSprites now;

    had.insert(known.begin(), known.end());
    if (!now.load(path, err, had)) {
        return false;
    }
    const auto time_of = [](const Times &files, const std::string &file) {
        const auto at = files.find(file + ".png");

        return at == files.end() ? fs::file_time_type::min() : at->second;
    };

    for (int nr = 1; nr < std::max(there.end(), now.end()) && there.folder() == path; nr++) {
        const std::string &before = there.file(nr), &after = now.file(nr);

        if (before != after || time_of(painted, before) != time_of(when.files, after)) {
            others.push_back(nr);
        }
    }
    for (const auto &[number, name] : now.names()) {
        had[number] = name;
    }
    there = std::move(now);
    numbers = std::move(had);
    painted = when.files;
    seen = std::move(when);
    return true;
}

std::vector<int> SpriteFiles::take_others()
{
    std::ranges::sort(others);
    others.erase(std::ranges::unique(others).begin(), others.end());
    return std::exchange(others, {});
}

bool SpriteFiles::changed(bool every_file) const
{
    const auto is_other = [this](const auto &one) {
        std::error_code ec;

        return fs::last_write_time(there.folder() + "/" + one.first, ec) != one.second || ec;
    };

    return std::ranges::any_of(seen.folders, is_other) || (every_file && std::ranges::any_of(seen.files, is_other));
}

void SpriteFiles::known()
{
    seen = look_at(there.folder());
}

bool SpriteFiles::quiet()
{
    Written now = look_at(there.folder());
    const bool same = now == last_look;

    last_look = std::move(now);
    return same;
}

bool SpriteFiles::may_change(std::string &err) const
{
    if (changed()) { /* what is known here is old: another name may be free */
        err = "Another program has just changed the pictures. Please try again.";
        return false;
    }
    return true;
}

/* the pictures as files, each filled up to whole blocks; false if one is too big */
static bool write_pictures(SpriteChange &change, const std::map<std::string, SDL_Surface *> &pictures, std::string &err)
{
    for (const auto &[file, picture] : pictures) {
        if (picture->w > NEW_SPRITE_SIZE_MAX || picture->h > NEW_SPRITE_SIZE_MAX) {
            err = "A picture is " + std::to_string(picture->w) + " x " + std::to_string(picture->h) +
                  ", but the limit is " + std::to_string(NEW_SPRITE_SIZE_MAX) + " on a side.";
            return false;
        }
        change.write(file + ".png", [picture](const std::string &path, std::string &why) {
            SDL_Surface *const whole = pad_to_blocks(picture);
            const bool saved = whole && SDL_SavePNG(whole, path.c_str());

            SDL_DestroySurface(whole);
            why = saved ? "" : path + ": " + SDL_GetError();
            return saved;
        });
    }
    return true;
}

bool SpriteFiles::add(const NewSprites &made, std::string &err)
{
    SpriteChange change(there.folder());

    if (!may_change(err) || !write_pictures(change, made.pictures, err)) {
        return false;
    }
    for (const auto &[sprite, lines] : made.facts) {
        change.write_lines(sprite, lines);
    }
    return change.finish(err) && scan(there.folder(), err);
}

bool SpriteFiles::replace(const std::map<std::string, SDL_Surface *> &pictures, std::string &err)
{
    SpriteChange change(there.folder());

    if (!may_change(err)) {
        return false;
    }
    for (const auto &[file, picture] : pictures) {
        if (fs::exists(there.folder() + "/" + file + ".png")) {
            change.remove(file + ".png");
        }
    }
    if (!write_pictures(change, pictures, err) || !change.finish(err) || !scan(there.folder(), err)) {
        return false;
    }
    for (const int nr : there.all()) { /* also when the old file was written in the same moment */
        if (pictures.contains(there.file(nr))) {
            others.push_back(nr);
        }
    }
    return true;
}

bool SpriteFiles::rename(const std::string &sprite, const std::string &to, std::string &err)
{
    if (!may_change(err) || !rename_sprite(there, sprite, to, err)) {
        return false;
    }
    for (auto &[number, name] : numbers) { /* what the map holds stays that picture */
        if (is_picture_of(name, sprite)) {
            name = to + name.substr(sprite.size());
        }
    }
    return scan(there.folder(), err);
}

bool SpriteFiles::remove(const std::string &sprite, std::string &err)
{
    return may_change(err) && remove_sprite(there, sprite, err) && scan(there.folder(), err);
}

bool SpriteFiles::say(const std::string &sprite, const TomlTable &lines, std::string &err)
{
    SpriteChange change(there.folder());

    if (!may_change(err)) {
        return false;
    }
    change.write_lines(sprite, lines);
    return change.finish(err) && scan(there.folder(), err);
}

SpriteInfo read_sprite_info(const std::string &path)
{
    SpriteInfo info;
    SDL_Surface *s = path.empty() ? nullptr : SDL_LoadPNG(path.c_str()); /* empty: a sprite without a file */

    if (!s) {
        return info;
    }
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);

    SDL_DestroySurface(s);
    if (!c) {
        return info;
    }
    unsigned long long r = 0, g = 0, b = 0, n = 0;

    for (int y = 0; y < c->h; y++) {
        const unsigned char *p = (const unsigned char *)c->pixels + (size_t)y * (size_t)c->pitch;

        for (int x = 0; x < c->w; x++, p += 4) {
            if (p[3] >= 128) {
                r += p[0];
                g += p[1];
                b += p[2];
                n++;
            }
        }
    }
    info.ok = true;
    info.w = c->w;
    info.h = c->h;
    if (n) {
        info.r = (unsigned char)(r / n);
        info.g = (unsigned char)(g / n);
        info.b = (unsigned char)(b / n);
    }
    info.coverage = (float)n / (float)(c->w * c->h);
    SDL_DestroySurface(c);
    return info;
}
