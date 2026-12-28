/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Getting new art in and out: reading source pictures, making sprites of them, changing what a sprite is called and what it
   is, and taking one out again. What changes the folder reads the library anew: its entries are others then. No window. */
#ifndef STUDIO_ART_IMPORT_H
#define STUDIO_ART_IMPORT_H

#include <SDL3/SDL_surface.h>
#include <map>
#include <string>
#include <vector>
#include "gfx/sprite_files.h"
#include "world/art_library.h"

/* each reader gives RGBA32 surfaces the caller frees (free_frames), or nothing with err */
std::vector<SDL_Surface *> read_pictures(const std::vector<std::string> &files, std::string &err);
/* the PNG files of a folder, by name */
std::vector<std::string> folder_pictures(const std::string &folder);
/* those of a character's folder: they may lie in folders for what they show (stand, walk, ...), as in the game's */
std::vector<std::string> character_pictures(const std::string &folder);
/* a sheet cut into cols x rows equal cells, row by row; fully clear cells are left out */
std::vector<SDL_Surface *> read_sheet(const std::string &file, int cols, int rows, std::string &err);
/* the pictures first .. first + count - 1 of another client's graphics pack */
std::vector<SDL_Surface *> read_pack(const std::string &folder, int first, int count, std::string &err);

/* makes a sprite of the pictures, in the folder of its kind; several walls are a sprite each.
   `art` says what it is and what somebody typed as its name. All or none. The first number, or -1 with err.
   `each_wall`: 2 if a lowered picture comes after each wall's own, 1 if they have none (tables). */
int add_art(SpriteFiles &files, ArtLibrary &library, const Art &art, const std::vector<SDL_Surface *> &pics,
            std::string &err, int each_wall = 2);
/* a picture that is to be a sprite of its own */
struct Import {
    std::string name; /* as typed; things/ goes before it if it does not begin with that or with items/ */
    SDL_Surface *picture;
};
/* All or none; their numbers go to `made`. */
bool add_things(SpriteFiles &files, const std::vector<Import> &things, std::vector<int> &made, std::string &err);
/* Which file holds which of a character's pictures. As in the game's folder it is told by the folder it lies in and its
   name: walk/up.1.png. If none is called so, the last number in each name is the offset after the first picture. Names
   numbered as sprites (the smallest over 447) count from the start of the character set the smallest lies in, so a set
   copied from the original client keeps its places even with pictures left out. Files with no number or one no
   character draws are left out. Empty with err when two files claim one offset or none fits. */
std::map<int, std::string> offset_files(const std::vector<std::string> &files, std::string &err);
/* the pictures another client's pack has of the character whose first picture is `first` */
std::map<int, SDL_Surface *> read_pack_character(const std::string &folder, int first, std::string &err);
/* saves a character's pictures (by offset) as a sprite of its own and adds it to the library. Pictures may be missing
   (the game draws nothing for those). The first number, or -1 with err. */
int add_character(SpriteFiles &files, ArtLibrary &library, const std::string &name,
                  const std::map<int, SDL_Surface *> &pics, std::string &err);
/* the asset's sprite */
const NamedSprite &sprite_of(const SpriteFiles &files, const Art &art);
/* writes what the asset is now: what it blocks, what it is to the light, a character's title. `shown` is the number of the
   picture somebody looked at while changing it: those of the asset that were no different from it change with it, an open
   door does not become a shut one. */
bool save_art(SpriteFiles &files, ArtLibrary &library, const Art &art, int shown, std::string &err);
/* what the asset's sprite would be called with the name somebody typed: as it is, if only its title changes (a
   character's). False with the reason if it cannot be. */
bool new_art_name(const Art &art, const std::string &typed, std::string &name, std::string &err);
/* gives the asset's sprite the name somebody typed; a character's is its title. The content's files name it too: see
   Desk::rename_art. */
bool rename_art(SpriteFiles &files, ArtLibrary &library, const Art &art, const std::string &typed, std::string &err);
/* takes the asset's sprite out: its files move to the folder .removed and its numbers are free again. The caller makes
   sure nothing uses them. */
bool remove_art(SpriteFiles &files, ArtLibrary &library, const Art &art, std::string &err);

#endif
