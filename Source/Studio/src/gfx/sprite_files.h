/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The game's sprites as PNG files (Resources/Graphics/NNNNN.png, one flat folder):
   where each one is, and what a sprite looks like on average (for the overview). */
#ifndef STUDIO_SPRITE_FILES_H
#define STUDIO_SPRITE_FILES_H

#include <string>
#include <vector>

struct SDL_Surface;

constexpr int MAX_SPRITE = 100000;
/* the numbers kept for sprites made later start here, above every picture and every character's sheet; an item's
   sprite field and the client's sprite table both reach 65535 */
constexpr int FIRST_NEW_SPRITE = 34768;
constexpr int ITEM_SPRITE_MAX = 65535;
constexpr int CLIENT_SPRITE_MAX = 65535;
constexpr int NEW_SPRITE_SIZE_MAX = 512; /* the longest side of an imported picture */

/* a character's pictures start at CHARACTER_SET_FIRST + n * the block's size: the server tells sets apart by that */
constexpr int CHARACTER_SET_FIRST = 2000;

struct SpriteInfo {
    bool ok = false;
    int w = 0, h = 0;
    unsigned char r = 0, g = 0, b = 0; /* the average of the opaque pixels */
    float coverage = 0;                /* the share of pixels that are opaque */
};

class SpriteFiles {
  public:
    /* scans <gfx> for NNNNN.png; false when it holds no sprite */
    bool scan(const std::string &gfx, std::string &err);
    /* the file of sprite nr, "" if it has none */
    std::string path(int nr) const;
    int count() const
    {
        return found;
    }
    /* the numbers of all sprites that have a file, ascending */
    std::vector<int> all() const;
    /* numbers that are not given out although they have no file (the art library's assets) */
    void hold(int first, int count);
    bool is_held(int nr) const
    {
        return nr > 0 && nr < MAX_SPRITE && held[(size_t)nr];
    }
    /* the first number in from..to that has no file and is not held, or -1 */
    int next_free(int from = FIRST_NEW_SPRITE, int to = ITEM_SPRITE_MAX) const;
    /* the first of `count` numbers in a row from `from` that are all free, or -1 */
    int next_run(int count, int from = FIRST_NEW_SPRITE, int to = ITEM_SPRITE_MAX) const;
    /* the highest free character set of `size` numbers for a new character, counting down from the top; -1 = none */
    int next_block(int size) const;
    /* sprite nr's file is gone: the number is free again */
    void forget(int nr);
    bool has_file(int nr) const
    {
        return nr > 0 && nr < MAX_SPRITE && has[(size_t)nr];
    }
    /* cuts the PNG `source` into a grid of cols x rows equal cells and saves each one that is not empty (fully
       transparent) as the next free sprite from `first`, row by row; the numbers made go to `made`. Refused, nothing
       written, when the picture does not divide evenly, a cell is over NEW_SPRITE_SIZE_MAX, or the numbers run out. */
    bool import_sheet(const std::string &source, int cols, int rows, int first, std::vector<int> &made,
                      std::string &err);
    /* copies the PNG `source` into the folder as sprite nr (written as 8-bit RGBA, padded to whole 32 pixel blocks). nr must be free and, for an item's
       sprite, at most ITEM_SPRITE_MAX; the picture at most NEW_SPRITE_SIZE_MAX on a side. */
    bool import_png(const std::string &source, int nr, bool for_item, std::string &err);
    /* saves the pictures as new sprites, all or none. wanted[i] > 0 asks for that number (kept when it is free and in
       range, else the next free one is used); 0 = the next free. The numbers made go to `made`. A picture over
       NEW_SPRITE_SIZE_MAX on a side refuses the whole import. */
    bool import_surfaces(const std::vector<SDL_Surface *> &pics, const std::vector<int> &wanted, std::vector<int> &made,
                         std::string &err);

  private:
    std::string root;
    std::vector<bool> has = std::vector<bool>(MAX_SPRITE); /* per sprite number: there is a file */
    std::vector<bool> held = std::vector<bool>(MAX_SPRITE);
    int found = 0;
};

/* reads the file's size and average colour (ok = false when it cannot be read) */
SpriteInfo read_sprite_info(const std::string &path);

#endif
