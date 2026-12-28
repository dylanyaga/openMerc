/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The sprites' numbers and names (sprite_table.h).
 */
#include "game/world/sprite_table.h"

#include <algorithm>
#include <cstdlib>

namespace {

/* a name in a row, "lit.2", without its number: "lit."; empty if it has none */
std::string row_of(const std::string &name)
{
    const size_t dot = name.rfind('.') + 1;
    const bool digits = dot && dot < name.size() &&
                        std::all_of(name.begin() + (long)dot, name.end(), [](char c) { return c >= '0' && c <= '9'; });

    return digits ? name.substr(0, dot) : "";
}

} // namespace

bool SpriteTable::take(const std::vector<std::string> &pictures)
{
    if (pictures.size() > (size_t)SPRITE_ID_MAX) {
        return false;
    }
    const SpriteTable was = std::move(*this);
    int last = was.names_.empty() ? 0 : was.names_.rbegin()->first;

    *this = {};
    for (const std::string &name : pictures) {
        add(was.number(name), name); /* (not if it is new) */
    }
    for (const std::string &name : pictures) {
        while (!numbers_.contains(name)) {
            last = last % SPRITE_ID_MAX + 1;
            add(last, name);
        }
    }
    return true;
}

bool SpriteTable::add(int number, const std::string &name)
{
    if (number < 1 || number > SPRITE_ID_MAX || name.empty() || names_.contains(number) || numbers_.contains(name)) {
        return false;
    }
    names_[number] = name;
    numbers_[name] = number;
    return true;
}

const std::string &SpriteTable::name(int number) const
{
    static const std::string none;
    const auto at = names_.find(number);

    return at == names_.end() ? none : at->second;
}

int SpriteTable::number(const std::string &name) const
{
    const auto at = numbers_.find(name);

    return at == numbers_.end() ? 0 : at->second;
}

SpriteIds SpriteTable::ids() const
{
    return {[this](int number) { return name(number); }, [this](const std::string &name) { return number(name); }};
}

std::vector<std::string> SpriteTable::in_folder(const std::string &folder) const
{
    std::vector<std::string> found;

    for (const auto &[number, name] : names_) {
        if (name.starts_with(folder)) {
            found.push_back(name.substr(folder.size()));
        }
    }
    std::ranges::sort(found);
    return found;
}

int SpriteTable::next(int number) const
{
    const std::string &its = name(number), row = row_of(its);
    const int after = row.empty() ? 0 : this->number(row + std::to_string(std::atoi(its.c_str() + row.size()) + 1));

    return after ? after : number;
}

int SpriteTable::in_row(int number, int place) const
{
    const std::string row = row_of(name(number));
    const int first = row.empty() ? 0 : this->number(row + "1");
    int at = first ? first : number;

    for (int i = 0; first && i < place; i++) {
        at = next(at);
    }
    return at;
}
