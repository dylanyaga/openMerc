/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What Studio edits: the server's content folder and the sprites' folder, and what was read from them. */
#ifndef STUDIO_PROJECT_H
#define STUDIO_PROJECT_H

#include <string>
#include <vector>
#include "gfx/sprite_files.h"
#include "world/art_library.h"
#include "world/map_data.h"

struct Project {
    std::string content, gfx; /* the folders */
    MapData map;
    SpriteFiles files;
    ArtLibrary art;                    /* the art by name, read from the files */
    std::vector<std::string> warnings; /* what is odd about the content folder, but no reason to stop */

    /* reads both folders; false with the reason when something is missing or cannot be read */
    bool load(std::string &err);
    /* the pictures there are and the library that names them, as they are now; false with err, and nothing changed */
    bool load_art(std::string &err);
    /* the sprites' names, for the content's files; the project must stay where it is meanwhile */
    SpriteIds ids() const
    {
        return ids_in(files.sprites());
    }
};

#endif
