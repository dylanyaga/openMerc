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

constexpr int MAX_SPRITE = 100000;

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

  private:
    std::string root;
    std::vector<bool> has; /* per sprite number: there is a file */
    int found = 0;
};

/* reads the file's size and average colour (ok = false when it cannot be read) */
SpriteInfo read_sprite_info(const std::string &path);

#endif
