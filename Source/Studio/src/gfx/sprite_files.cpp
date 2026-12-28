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
#include "Common/sprite_change.h"
#include "gfx/art_fit.h"

static std::filesystem::file_time_type written(const std::string &folder)
{
    std::error_code ec;
    const auto when = std::filesystem::last_write_time(std::filesystem::path(folder) / SPRITE_NUMBERS_FILE, ec);

    return ec ? std::filesystem::file_time_type::min() : when;
}

bool SpriteFiles::scan(const std::string &folder, std::string &err)
{
    const auto when = written(folder); /* before it is read: a change meanwhile is seen then */
    NumberedSprites now;

    if (!now.load(folder, err)) {
        return false;
    }
    there = std::move(now);
    seen = when;
    return true;
}

int SpriteFiles::next_run(int count) const
{
    return free_run(count, [this](int nr) { return there.taken(nr); });
}

int SpriteFiles::next_character() const
{
    const std::vector<int> free = free_character_sets([this](int nr) { return there.taken(nr); });

    return free.empty() ? -1 : free[0];
}

bool SpriteFiles::changed() const
{
    return written(there.folder()) != seen;
}

void SpriteFiles::known()
{
    seen = written(there.folder());
}

bool SpriteFiles::may_change(std::string &err) const
{
    if (changed()) { /* what is known here is old: another number may be free, another name */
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
    std::map<int, std::string> numbers = there.names();
    SpriteChange change(there.folder());

    if (!may_change(err) || !write_pictures(change, made.pictures, err)) {
        return false;
    }
    for (const auto &[sprite, lines] : made.facts) {
        change.write_lines(sprite, lines);
    }
    numbers.insert(made.numbers.begin(), made.numbers.end());
    change.write(SPRITE_NUMBERS_FILE, sprite_numbers_text(numbers));
    return change.finish(err) && scan(there.folder(), err);
}

bool SpriteFiles::replace(const std::map<std::string, SDL_Surface *> &pictures, std::string &err)
{
    SpriteChange change(there.folder());

    if (!may_change(err)) {
        return false;
    }
    for (const auto &[file, picture] : pictures) {
        if (std::filesystem::exists(there.folder() + "/" + file + ".png")) {
            change.remove(file + ".png");
        }
    }
    if (!write_pictures(change, pictures, err)) {
        return false;
    }
    /* the numbers stay as they are, but by their file another program sees that something is new */
    change.write(SPRITE_NUMBERS_FILE, sprite_numbers_text(there.names()));
    return change.finish(err) && scan(there.folder(), err);
}

bool SpriteFiles::rename(const std::string &sprite, const std::string &to, std::string &err)
{
    return may_change(err) && rename_sprite(there, sprite, to, err) && scan(there.folder(), err);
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
