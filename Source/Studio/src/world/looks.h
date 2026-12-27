/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The looks a character can have, by name. A look is a set of animation pictures, known by the number of its first one;
   the art library names it. Nothing else is one, even if a character of the content wears it. */
#pragma once

#include <string>
#include <vector>
#include "world/art_library.h"
#include "world/map_data.h"

struct Look {
    int sprite = 0; /* the first picture's number: what a character's `sprite` holds */
    std::string name;
    int worn = 0;                     /* how many characters wear it */
    std::vector<std::string> wearers; /* their names, each once */
};

/* every look, by name */
std::vector<Look> looks(const MapData &map, const ArtLibrary &art);
/* whether the sprite is one of them */
bool is_look(const ArtLibrary &art, int sprite);
/* whether the text (any case, empty: always) is in its name, in a wearer's, or is its number */
bool look_matches(const Look &look, const std::string &text);
/* who wears it, in a line: "worn by 3: Guard, Cityguard" */
std::string look_wearers(const Look &look);
