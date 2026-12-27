/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The dialog with the characters there are, to open one. */
#ifndef FIGURES_CHOOSE_CHARACTER_H
#define FIGURES_CHOOSE_CHARACTER_H

#include <string>
#include <vector>

#include "app/textures.h"
#include "edit/character_files.h"

/* The file of the one that is clicked, and the dialog closes; empty until then. `open`: the one that is open now. */
std::string choose_character(const std::vector<CharacterFile> &characters, const std::string &open, Textures &textures);

#endif
