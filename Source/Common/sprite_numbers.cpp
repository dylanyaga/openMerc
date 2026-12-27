/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "Common/sprite_numbers.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

bool NumberedSprites::load(const std::string &folder, std::string &err)
{
    const std::string file = folder + "/" + SPRITE_NUMBERS_FILE;
    std::ifstream in(file, std::ios::binary);
    std::stringstream text;
    NumberedSprites read;
    TomlTable lines;

    *this = {};
    read.folder_ = folder;
    if (!read.book_.load(folder, err)) {
        return false;
    }
    text << in.rdbuf();
    if (!in) {
        err = file + ": it cannot be read";
        return false;
    }
    if (!toml_parse(text.str(), lines, err)) {
        err = file + ": " + err;
        return false;
    }
    read.by_number_.resize(CLIENT_SPRITE_MAX + 1);
    read.numbers_.resize(read.book_.pictures().size());
    for (const auto &[key, value] : lines) {
        const bool digits = key.size() <= 5 && std::ranges::all_of(key, [](char c) { return c >= '0' && c <= '9'; });
        const int number = digits ? std::atoi(key.c_str()) : 0;
        const int picture = value.type == TomlValue::Type::string ? read.book_.find(value.string) : -1;

        if (number < 1 || number > CLIENT_SPRITE_MAX) {
            err = file + ": " + key + ": expected a number from 1 to " + std::to_string(CLIENT_SPRITE_MAX);
            return false;
        }
        if (picture < 0) {
            err = file + ": " + key + ": there is no picture " + value.string;
            return false;
        }
        const SpritePicture &p = read.book_.pictures()[(size_t)picture];
        const std::vector<std::string> &set = read.book_.sprites()[(size_t)p.sprite].set;

        int &its = read.numbers_[(size_t)picture];

        if (its) {
            err = file + ": " + key + ": " + p.name + " has the number " + std::to_string(its) + " already";
            return false;
        }
        its = number;
        read.names_[number] = value.string;
        for (int i = 0; i < (set.empty() ? 1 : CHARACTER_BLOCK) && number + i <= CLIENT_SPRITE_MAX; i++) {
            const std::string file_of_it = set.empty() ? p.file : (size_t)i < set.size() ? set[(size_t)i] : "";

            read.by_number_[(size_t)(number + i)] = {picture, true, file_of_it};
        }
    }
    *this = std::move(read);
    return true;
}

const std::string &NumberedSprites::file(int number) const
{
    static const std::string none;

    return number > 0 && (size_t)number < by_number_.size() ? by_number_[(size_t)number].file : none;
}

std::string NumberedSprites::path(int number) const
{
    const std::string &name = file(number);

    return name.empty() ? "" : folder_ + "/" + name + ".png";
}

const SpritePicture *NumberedSprites::picture(int number) const
{
    return file(number).empty() ? nullptr : &book_.pictures()[(size_t)by_number_[(size_t)number].picture];
}

std::vector<int> NumberedSprites::all() const
{
    std::vector<int> out;

    for (int number = 1; number < (int)by_number_.size(); number++) {
        if (!by_number_[(size_t)number].file.empty()) {
            out.push_back(number);
        }
    }
    return out;
}

bool NumberedSprites::taken(int number) const
{
    return number > 0 && (size_t)number < by_number_.size() && by_number_[(size_t)number].taken;
}

int NumberedSprites::number_of(const std::string &picture) const
{
    return number_at(book_.find(picture), 0);
}

int NumberedSprites::number_at(int picture, int number) const
{
    const int its = picture >= 0 ? numbers_[(size_t)picture] : 0;

    return its ? its : number;
}

const SpriteFacts &NumberedSprites::facts(int number) const
{
    static const SpriteFacts nothing;
    const SpritePicture *const p = picture(number);

    return p ? p->facts : nothing;
}

int NumberedSprites::after(int number, int steps) const
{
    const SpritePicture *p = picture(number);

    for (int i = 0; p && p->next >= 0 && i < steps; i++) {
        number = number_at(p->next, number);
        p = &book_.pictures()[(size_t)p->next];
    }
    return number;
}

int NumberedSprites::low(int number) const
{
    const SpritePicture *const p = picture(number);

    return p && &book_.pictures()[(size_t)p->low] != p ? number_at(p->low, number) : number;
}

std::string sprite_numbers_text(const std::map<int, std::string> &names)
{
    std::string text =
            "# The numbers that the map, the items and the characters still have for the sprites; of a character "
            "its first.\n# Studio and Sprite Studio add theirs.\n";

    for (const auto &[number, name] : names) {
        text += std::to_string(number) + " = " + toml_quote(name) + "\n";
    }
    return text;
}

std::vector<int> free_character_sets(const std::function<bool(int)> &taken)
{
    std::vector<int> out;

    for (int first = CHARACTER_SET_FIRST; first + CHARACTER_BLOCK <= CLIENT_SPRITE_MAX + 1; first += CHARACTER_BLOCK) {
        bool free = first >= FIRST_NEW_SPRITE;

        for (int nr = first; free && nr < first + CHARACTER_BLOCK; nr++) {
            free = !taken(nr);
        }
        if (free) {
            out.insert(out.begin(), first);
        }
    }
    return out;
}

int free_run(int count, const std::function<bool(int)> &taken, int from, int to)
{
    int run = 0;

    for (int nr = std::max(from, 1); nr <= to; nr++) {
        run = taken(nr) ? 0 : run + 1;
        if (run == count) {
            return nr - count + 1;
        }
    }
    return -1;
}
