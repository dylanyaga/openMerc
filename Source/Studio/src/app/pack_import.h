/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The sprite chooser's "Import from a graphics pack": pick a folder with the original game's (or another Astonia
   client's) gx00/pnglib files or loose pictures, tick the sprites to take, import them as new sprites. */
#ifndef STUDIO_PACK_IMPORT_H
#define STUDIO_PACK_IMPORT_H

#include <map>
#include <set>
#include <string>
#include <vector>
#include "Common/file_dialog.h"
#include "gfx/legacy_pack.h"
#include "gfx/sprite_store.h"

struct SpriteChoice;

/* the pack being browsed; the thumbnails are made when a cell is first drawn */
struct PackImport {
    struct Thumbs {
        std::map<int, Sprite> by_number;

        Thumbs() = default;
        Thumbs(const Thumbs &) = delete; /* they own their textures */
        Thumbs &operator=(const Thumbs &) = delete;
        ~Thumbs();
        void clear();
    };
    LegacyPack pack;
    bool opened = false;
    std::set<int> picked;
    std::vector<int> shown; /* indexes into pack.entries() after the filter */
    char path[512] = {};
    char filter[32] = {}, last_filter[32] = {};
    bool keep_numbers = false;
    std::string note;
    bool note_bad = false;
    FileDialog dialog;
    Thumbs thumbs;
};

/* draws the section (a collapsing header); calls choice.imported for each sprite made. Returns the first number
   made, or 0. */
int pack_import(const SpriteChoice &choice, PackImport &ui);

#endif
