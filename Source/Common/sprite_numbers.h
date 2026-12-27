/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The numbers that the map, the items and the characters still have for the sprites. Sprites/numbers.toml says which one is
   whose: 551 = "scenery/walls/stone_1". A character has a block of them: the line is for its first, its pictures follow in
   the order of their places. A picture has one number, or none. */
#ifndef OPENMERC_COMMON_SPRITE_NUMBERS_H
#define OPENMERC_COMMON_SPRITE_NUMBERS_H

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Common/sprite_book.h"

/* the numbers kept for sprites made later start here, above every picture and every character's sheet; an item's
   sprite field and the client's sprite table both reach 65535 */
inline constexpr int FIRST_NEW_SPRITE = 34768;
inline constexpr int ITEM_SPRITE_MAX = 65535;
inline constexpr int CLIENT_SPRITE_MAX = 65535;

/* a character's pictures start at CHARACTER_SET_FIRST + n * CHARACTER_BLOCK: the server tells sets apart by that */
inline constexpr int CHARACTER_SET_FIRST = 2000;
inline constexpr int CHARACTER_BLOCK = 1024;

inline constexpr const char *SPRITE_NUMBERS_FILE = "numbers.toml";

/* The sprites of a folder by number. */
class NumberedSprites {
  public:
    /* reads the folder and its numbers; false with the file and the reason in `err`, and nothing in it */
    bool load(const std::string &folder, std::string &err);
    /* Reads the folder and counts its pictures itself, from 1; the characters come last, each with all its places. For a
       program that shows its numbers to nobody. */
    bool load_counted(const std::string &folder, std::string &err);

    const std::string &folder() const
    {
        return folder_;
    }
    const SpriteBook &book() const
    {
        return book_;
    }
    /* the lines of the file */
    const std::map<int, std::string> &names() const
    {
        return names_;
    }
    /* the picture's file below the folder, without .png; "": the number has none */
    const std::string &file(int number) const;
    /* the whole path, or "" */
    std::string path(int number) const;
    /* a character's, whichever of its numbers: the one that stands for all; nullptr: the number has no picture */
    const SpritePicture *picture(int number) const;
    /* what it is; of a number without a picture what goes without saying */
    const SpriteFacts &facts(int number) const;
    /* The picture that is so many further on in its row, the next stage of wear or of an animation; the last one if the
       row ends before that. A number without a picture stays itself, and so does a character's. */
    int after(int number, int steps) const;
    /* the one drawn instead while walls are hidden; itself if nothing is */
    int low(int number) const;
    /* the numbers that have a picture, ascending */
    std::vector<int> all() const;
    /* it has a picture, or it is in the block of a character */
    bool taken(int number) const;
    /* it is in the block of a character */
    bool is_character(int number) const;
    /* a picture's number; 0: it has none */
    int number_of(const std::string &picture) const;
    /* the first number above all that are taken, a character's too: it and those after it have no picture */
    int end() const
    {
        return by_number_.empty() ? 1 : (int)by_number_.size();
    }

  private:
    struct Entry {
        int picture = -1; /* in the book */
        bool taken = false;
        std::string file;
    };

    /* from there on the picture (a character: all of them) */
    void give(int number, int picture);
    /* the number of a picture in the book; `number` if it has none */
    int number_at(int picture, int number) const;

    std::string folder_;
    SpriteBook book_;
    std::map<int, std::string> names_;
    std::vector<int> numbers_; /* by picture in the book, 0: none */
    std::vector<Entry> by_number_;
};

/* the text of the file */
std::string sprite_numbers_text(const std::map<int, std::string> &names);

/* the first numbers of the sets that are free for a new character, in the order they are given out: from the top down.
   `taken` says whether a number has a picture or is kept for one. */
std::vector<int> free_character_sets(const std::function<bool(int)> &taken);

/* the lowest number from which `count` are free in a row, for a new thing; -1: there is no room */
int free_run(int count, const std::function<bool(int)> &taken, int from = FIRST_NEW_SPRITE, int to = ITEM_SPRITE_MAX);

#endif
