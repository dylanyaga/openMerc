/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Getting new art in and out: reading source pictures, saving them as a run of new sprites with an entry in the art
   library, and taking an entry out again. No window. */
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
/* a sheet cut into cols x rows equal cells, row by row; fully clear cells are left out */
std::vector<SDL_Surface *> read_sheet(const std::string &file, int cols, int rows, std::string &err);
/* the pictures first .. first + count - 1 of another client's graphics pack */
std::vector<SDL_Surface *> read_pack(const std::string &folder, int first, int count, std::string &err);

/* saves the pictures as a run of new numbers and adds `art` (its name, kind and status) to the library in `gfx`.
   All or none. The first number, or -1 with err. */
int add_art(SpriteFiles &files, ArtLibrary &library, const std::string &gfx, Art art,
            const std::vector<SDL_Surface *> &pics, std::string &err);
/* which file holds which of a character's pictures: the last number in each name is the offset after the first
   picture. Names numbered as sprites (the smallest over 447) count from the start of the character set the smallest
   lies in, so a set copied from the game keeps its places even with pictures left out. Files with no number or one no
   character draws are left out. Empty with err when two files claim one offset or none fits. */
std::map<int, std::string> offset_files(const std::vector<std::string> &files, std::string &err);
/* the pictures another client's pack has of the character whose first picture is `first` */
std::map<int, SDL_Surface *> read_pack_character(const std::string &folder, int first, std::string &err);
/* saves a character's pictures (by offset) into a set of its own and adds it to the library. Pictures may be missing
   (the game draws nothing for those). The first number, or -1 with err. */
int add_character(SpriteFiles &files, ArtLibrary &library, const std::string &gfx, const std::string &name,
                  const std::map<int, SDL_Surface *> &pics, std::string &err);
/* copies the character at `first` to `folder` as NNN.png by offset, a set to repaint. Nothing is replaced. The number
   of pictures, or -1 with err. */
int export_character(const SpriteFiles &files, int first, const std::string &folder, std::string &err);
/* takes entry `index` out: its pictures move to <gfx>/.removed/ and its numbers are free again. The caller makes sure
   nothing uses them. */
bool remove_art(SpriteFiles &files, ArtLibrary &library, const std::string &gfx, size_t index, std::string &err);

#endif
