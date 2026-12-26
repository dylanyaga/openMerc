/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The numbers of the game's pictures. Each picture is a file NNNNN.png in one folder (Resources/Graphics). Shared by
   Studio and Sprite Studio, which both give numbers to new ones. */
#ifndef OPENMERC_COMMON_SPRITE_NUMBERS_H
#define OPENMERC_COMMON_SPRITE_NUMBERS_H

#include <functional>
#include <string>
#include <vector>

/* the numbers kept for sprites made later start here, above every picture and every character's sheet; an item's
   sprite field and the client's sprite table both reach 65535 */
inline constexpr int FIRST_NEW_SPRITE = 34768;
inline constexpr int ITEM_SPRITE_MAX = 65535;
inline constexpr int CLIENT_SPRITE_MAX = 65535;

/* a character's pictures start at CHARACTER_SET_FIRST + n * CHARACTER_BLOCK: the server tells sets apart by that */
inline constexpr int CHARACTER_SET_FIRST = 2000;
inline constexpr int CHARACTER_BLOCK = 1024;

/* the number of a sprite's file; 0 if the name is none (stone_red.png and the like) */
int sprite_number(const std::string &file_name);
/* "00551.png" */
std::string sprite_file(int number);

/* the first numbers of the sets that are free for a new character, in the order they are given out: from the top down.
   `taken` says whether a number has a picture or is kept for one. */
std::vector<int> free_character_sets(const std::function<bool(int)> &taken);

/* the lowest number from which `count` are free in a row, for a new thing; -1: there is no room */
int free_run(int count, const std::function<bool(int)> &taken, int from = FIRST_NEW_SPRITE, int to = ITEM_SPRITE_MAX);

#endif
