/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The characters in a folder, for somebody to choose one by how it looks. */
#ifndef FIGURES_CHARACTER_FILES_H
#define FIGURES_CHARACTER_FILES_H

#include <string>
#include <vector>

#include "draw/picture.h"

struct CharacterFile {
    std::string path;
    Picture picture; /* standing, half towards the eye */
};

/* all in the folder, by path; what can't be read as a character is left out */
std::vector<CharacterFile> characters_in(const std::string &figures);

#endif
