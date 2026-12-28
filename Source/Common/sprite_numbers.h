/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A program with pictures calls each of them by a number while it runs. The number means nothing outside it: files say a
   name (Common/sprite_book.h), and the server tells the names of its own numbers (Common/wire_sprites.h). */
#ifndef OPENMERC_COMMON_SPRITE_NUMBERS_H
#define OPENMERC_COMMON_SPRITE_NUMBERS_H

#include <map>
#include <string>
#include <vector>

#include "Common/sprite_book.h"

/* the folder of trees: a sprite is one because it lies there, no file says so */
inline constexpr const char *TREES = "scenery/trees/";

/* The sprites of a folder by number. */
class NumberedSprites {
  public:
    /* Reads the folder; false with the file and the reason in `err`, and nothing in it. Each picture gets a number, a
       character one for each of its places, in a row. A picture that has one in `known` keeps it, and what is new comes
       after all of those: the numbers a running program holds stay right, also that of a picture that is gone. */
    bool load(const std::string &folder, std::string &err, const std::map<int, std::string> &known = {});

    const std::string &folder() const
    {
        return folder_;
    }
    const SpriteBook &book() const
    {
        return book_;
    }
    /* the pictures by number; a character by its first */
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
    /* the one drawn instead while walls (or trees) are hidden; itself if nothing is */
    int low(int number) const;
    /* it lies in the folder of trees (TREES): it is hidden with the trees, all else that has a low one with the walls */
    bool is_tree(int number) const;
    /* the numbers that have a picture, ascending */
    std::vector<int> all() const;
    /* it is one of a character's, whether he has a picture there or not */
    bool is_character(int number) const;
    /* a picture's number; 0: it has none */
    int number_of(const std::string &picture) const;
    /* the first number above all that were given: it and those after it have no picture */
    int end() const
    {
        return by_number_.empty() ? 1 : (int)by_number_.size();
    }

  private:
    struct Entry {
        int picture = -1; /* in the book */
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

#endif
