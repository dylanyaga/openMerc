/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The game's sprites as PNG files (Resources/Sprites, Common/sprite_book.h): where each number's is, new ones, and what a
   sprite looks like on average (for the overview). The numbers are Studio's own (Common/sprite_numbers.h): a picture keeps
   its as long as Studio runs, also under another name. */
#ifndef STUDIO_SPRITE_FILES_H
#define STUDIO_SPRITE_FILES_H

#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include "Common/sprite_numbers.h"

struct SDL_Surface;

constexpr int NEW_SPRITE_SIZE_MAX = 512; /* the longest side of an imported picture */

struct SpriteInfo {
    bool ok = false;
    int w = 0, h = 0;
    unsigned char r = 0, g = 0, b = 0; /* the average of the opaque pixels */
    float coverage = 0;                /* the share of pixels that are opaque */
};

/* sprites to be added in one go */
struct NewSprites {
    std::map<std::string, SDL_Surface *> pictures; /* by their files below the folder, without .png */
    std::map<std::string, TomlTable> facts;        /* the lines of a sprite's text file */
};

class SpriteFiles {
  public:
    /* Reads the folder; false with the reason, and what was read before stays. A picture has the number it had here, or
       else in `known`. */
    bool scan(const std::string &folder, std::string &err, const std::map<int, std::string> &known = {});
    const NumberedSprites &sprites() const
    {
        return there;
    }
    /* the file of sprite nr, "" if it has none */
    std::string path(int nr) const
    {
        return there.path(nr);
    }
    bool has_file(int nr) const
    {
        return !there.file(nr).empty();
    }
    /* the numbers of all sprites that have a file, ascending */
    std::vector<int> all() const
    {
        return there.all();
    }
    /* The numbers that have another picture, or none, since this was asked last: whatever changed it, and also if it was
       painted over in its file. */
    std::vector<int> take_others();
    bool has_others() const
    {
        return !others.empty();
    }
    /* Whether another program has changed the sprites since they were read here, or since known(): Sprite Studio, or
       somebody who puts files there. Files that are new, gone, or written as programs do that lose nothing (another file
       takes the place) are seen by their folders. `every_file`: one that was painted over in place too, which takes
       longer. */
    bool changed(bool every_file = false) const;
    void known();
    /* whether nothing has changed since this was asked last: whoever changes them is done */
    bool quiet();
    /* Changes the folder and reads it again: all of it or nothing, false with the reason. Pictures are written as 8-bit
       RGBA, padded to whole 32 pixel blocks; one over NEW_SPRITE_SIZE_MAX on a side refuses them all. */
    bool add(const NewSprites &made, std::string &err);
    /* Other pictures in the place of some there are, by their files below the folder, without .png. The old files go to
       the folder .removed; where there was none, a variant has a picture of its own now. */
    bool replace(const std::map<std::string, SDL_Surface *> &pictures, std::string &err);
    bool rename(const std::string &sprite, const std::string &to, std::string &err);
    bool remove(const std::string &sprite, std::string &err);
    /* the lines of the sprite's text file */
    bool say(const std::string &sprite, const TomlTable &lines, std::string &err);

  private:
    using Times = std::map<std::string, std::filesystem::file_time_type>;

    /* when the folders of the sprites and their files were written last, by their paths below it */
    struct Written {
        Times folders, files;

        bool operator==(const Written &) const = default;
    };

    NumberedSprites there;
    std::map<int, std::string> numbers; /* all that were given, also those of pictures that are gone */
    Times painted;                      /* the files when they were read */
    Written seen, last_look;            /* what changed() and quiet() go by */
    std::vector<int> others;

    static Written look_at(const std::string &folder);
    bool may_change(std::string &err) const;
};

/* reads the file's size and average colour (ok = false when it cannot be read) */
SpriteInfo read_sprite_info(const std::string &path);

#endif
