/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Changing the folder of sprites (Common/sprite_book.h): Studio and Sprite Studio. */
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Common/sprite_numbers.h"

/* Several changes to the files of a folder that are made as one: after finish() all of them are there, or none is. New
   files wait beside their places until then, so a full disk costs nothing. Names are below the folder, with the ending. */
class SpriteChange {
  public:
    explicit SpriteChange(std::string folder) : folder_(std::move(folder))
    {}
    ~SpriteChange();
    SpriteChange(const SpriteChange &) = delete;
    SpriteChange &operator=(const SpriteChange &) = delete;

    /* a new file, or another in the place of an old one. `save` writes it to the path it is given. */
    using Save = std::function<bool(const std::string &path, std::string &err)>;
    bool write(const std::string &file, const Save &save);
    bool write(const std::string &file, const std::string &text);
    /* the text file of a sprite; with nothing to say it has none */
    bool write_lines(const std::string &sprite, const TomlTable &lines);
    /* it is called something else then */
    void move(const std::string &file, const std::string &to);
    /* it lies in the folder .removed then */
    void remove(const std::string &file);

    /* false with the reason, also if a write() before failed */
    bool finish(std::string &err);

  private:
    struct Step {
        std::string from, to; /* whole paths */
        bool replaces;        /* what is there may go */
    };

    std::string folder_, err_;
    std::vector<Step> steps_, done_; /* done_: how to take back what was done */
    std::vector<std::string> waiting_, old_;

    bool fits(const std::string &file);
    std::string free_path_in_removed(const std::string &file) const;
    bool rename(const std::string &from, const std::string &to);
};

/* what somebody typed as a name for a file: "Big red vase!" is big_red_vase */
std::string sprite_word(const std::string &typed);
/* The same with folders, below that of its kind: "things/" and "Lamps/Old lamp" are things/lamps/old_lamp. "" if nothing of
   it can be a name. */
std::string sprite_path(const std::string &kind, const std::string &typed);
/* the name, or the first of NAME_2, NAME_3, ... that no sprite has */
std::string free_sprite_name(const SpriteBook &book, const std::string &name);

/* the picture belongs to the sprite: things/door and things/door.open to things/door, things/doorbell does not */
bool is_picture_of(const std::string &picture, const std::string &sprite);
/* The sprite is called `to`: its files, the numbers of its pictures, and the lines of other sprites that name it. */
bool rename_sprite(const NumberedSprites &sprites, const std::string &from, const std::string &to, std::string &err);
/* Its files go to the folder .removed, its numbers are free. Not while another sprite needs it. */
bool remove_sprite(const NumberedSprites &sprites, const std::string &name, std::string &err);
