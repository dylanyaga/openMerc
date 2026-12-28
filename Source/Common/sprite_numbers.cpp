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

namespace {

/* how many numbers in a row a picture takes: a character has one for each place */
int numbers_of(const std::string &picture)
{
    return picture.starts_with("characters/") ? CHARACTER_PLACES : 1;
}

} // namespace

bool NumberedSprites::load(const std::string &folder, std::string &err, const std::map<int, std::string> &known)
{
    NumberedSprites read;
    int end = 1;

    *this = {};
    read.folder_ = folder;
    if (!read.book_.load(folder, err)) {
        return false;
    }
    const std::vector<SpritePicture> &pictures = read.book_.pictures();

    read.numbers_.resize(pictures.size());
    for (const auto &[number, name] : known) {
        end = std::max(end, number + numbers_of(name));
    }
    read.by_number_.resize((size_t)end);
    for (const auto &[number, name] : known) {
        if (const int picture = read.book_.find(name); picture >= 0 && !read.numbers_[(size_t)picture]) {
            read.give(number, picture);
        }
    }
    for (const bool characters : {false, true}) {
        for (size_t n = 0; n < pictures.size(); n++) {
            const int places = numbers_of(pictures[n].name);

            if (!read.numbers_[n] && (places > 1) == characters) {
                read.by_number_.resize((size_t)(end + places));
                read.give(end, (int)n);
                end += places;
            }
        }
    }
    *this = std::move(read);
    return true;
}

void NumberedSprites::give(int number, int picture)
{
    const SpritePicture &p = book_.pictures()[(size_t)picture];
    const std::vector<std::string> &set = book_.sprites()[(size_t)p.sprite].set;

    names_[number] = p.name;
    numbers_[(size_t)picture] = number;
    by_number_[(size_t)number] = {picture, p.file};
    for (size_t place = 0; place < set.size(); place++) {
        by_number_[(size_t)number + place] = {picture, set[place]};
    }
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

bool NumberedSprites::is_character(int number) const
{
    const int picture = number > 0 && (size_t)number < by_number_.size() ? by_number_[(size_t)number].picture : -1;

    return picture >= 0 && !book_.sprites()[(size_t)book_.pictures()[(size_t)picture].sprite].set.empty();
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

bool NumberedSprites::is_tree(int number) const
{
    const SpritePicture *const p = picture(number);

    return p && p->name.starts_with(TREES);
}
