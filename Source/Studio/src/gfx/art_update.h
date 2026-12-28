/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Other pictures for a sprite that is there, and variants of one: sprites that have the pictures and the facts of another
   until they get their own. */
#ifndef STUDIO_ART_UPDATE_H
#define STUDIO_ART_UPDATE_H

#include <SDL3/SDL_surface.h>
#include <map>
#include <string>
#include <vector>
#include "gfx/sprite_files.h"
#include "world/art_library.h"

/* Puts the pictures in the place of those with the numbers; the sprite keeps its name, its facts and its uses. A character
   can get one it did not have. A picture of the ground is cut to the tile's diamond. The old files go to .removed.
   `others`: every number that has another picture now, or none; a variant shows the new ones of its base too. */
bool replace_pictures(SpriteFiles &files, ArtLibrary &library, const Art &art,
                      const std::map<int, SDL_Surface *> &pictures, std::vector<int> &others, std::string &err);

/* The files for a character's pictures by the numbers they are for, each file's told by the last number in its name, as
   export_character gives them; empty with the reason. */
std::map<int, std::string> numbered_files(const Art &character, const std::vector<std::string> &files,
                                          std::string &err);

/* what a variant is called if nobody types a name: a character's title, else the name below the folder of its kind */
std::string variant_name(const SpriteFiles &files, const Art &art);
/* A sprite with the name somebody typed (a character: its title) that is a variant of the asset's. Its first number, or
   -1 with the reason. */
int add_variant(SpriteFiles &files, ArtLibrary &library, const Art &art, const std::string &typed, std::string &err);

#endif
