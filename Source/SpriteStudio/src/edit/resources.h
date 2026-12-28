/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The Resources folder of openMerc: where it is, and the one somebody chose because it could not be found. */
#ifndef FIGURES_RESOURCES_H
#define FIGURES_RESOURCES_H

#include <optional>
#include <string>

struct Resources {
    std::string figures, graphics; /* the characters' files; the game's pictures */

    bool operator==(const Resources &) const = default;
};

/* The two folders in this one. The top folder of openMerc is as good, and so is one of the two themselves. nullopt with
   err, which says what is missing. */
std::optional<Resources> resources_in(const std::string &folder, std::string &err);

/* Those of a program that lies in this folder: beside it (the package others download), else those of its checkout (it lies
   in Source/SpriteStudio/build/linux there), else in the folder it was started from, else the ones chosen before. Empty
   names if there are none. */
Resources find_resources(const std::string &program_folder, const std::string &chosen);

/* the character to begin with: the mercenary, else the first by name; empty if there is none */
std::string first_character(const std::string &figures);

inline constexpr const char *SETTINGS = "Sprite Studio"; /* whose settings' file it is (Common/find_folder.h) */

/* The folder that was chosen, kept in the settings' file; empty if there is none. */
std::string remembered_folder(const std::string &settings);
bool remember_folder(const std::string &settings, const std::string &folder, std::string &err);

#endif
