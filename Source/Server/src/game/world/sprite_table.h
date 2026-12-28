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
 * What this world calls its sprites. People and files say a name (things/lamps/torch.lit.2: Common/sprite_book.h). Records,
 * the map and the wire say a number, which is shorthand and means nothing by itself; a character has one, whatever he does.
 * The table is filled from the folder of sprites when content is loaded, and kept in world.db: a running server needs no
 * pictures.
 */
#ifndef OPENMERC_SPRITE_TABLE_H
#define OPENMERC_SPRITE_TABLE_H

#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "Common/pictures.h"
#include "Common/sprite_book.h"
#include "Common/sprite_ids.h"

class SpriteTable {
  public:
    /* The pictures of a folder, instead of what it had. One it knows keeps its number, which records hold; a new one gets a
       number after all of them, or a free one when there are none left. False: there are more than a world can number. */
    bool take(const std::vector<std::string> &pictures);
    /* false: the number or the name is there already, or cannot be one */
    bool add(int number, const std::string &name);

    const std::map<int, std::string> &names() const
    {
        return names_;
    }
    /* "": none has the number */
    const std::string &name(int number) const;
    /* 0: there is no such sprite */
    int number(const std::string &name) const;
    /* one the code names; 0 in a world that knows no sprites */
    int number(Picture p) const
    {
        return number(name_of(p));
    }
    /* whether the number is this one's */
    bool is(int number, Picture p) const
    {
        return number && number == this->number(p);
    }

    /* the same for what reads and writes content files; the table must stay where it is meanwhile */
    SpriteIds ids() const;

    /* the names that begin with a folder's ("characters/"), without it, by the alphabet */
    std::vector<std::string> in_folder(const std::string &folder) const;

    /* the picture after it in its row (a sword's stages of wear); itself if it is the last, or in no row */
    int next(int number) const;
    /* the picture at a place of the row it stands in, 0 = the first; the last one if the row is shorter */
    int in_row(int number, int place) const;

    bool operator==(const SpriteTable &) const = default;

  private:
    std::map<int, std::string> names_;
    std::unordered_map<std::string, int> numbers_;
};

#endif
