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
#include <cstdio>
#include <cstdlib>

int sprite_number(const std::string &file_name)
{
    const bool digits =
            file_name.size() == 9 && file_name.ends_with(".png") &&
            std::all_of(file_name.begin(), file_name.begin() + 5, [](char c) { return c >= '0' && c <= '9'; });

    return digits ? std::atoi(file_name.c_str()) : 0;
}

std::string sprite_file(int number)
{
    char name[24];

    snprintf(name, sizeof(name), "%05d.png", number);
    return name;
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
