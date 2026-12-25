/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* Where the folders of this checkout are, wherever the program was started from, and where its settings are kept. */
#ifndef OPENMERC_COMMON_FIND_FOLDER_H
#define OPENMERC_COMMON_FIND_FOLDER_H

#include <string>

/* The first of the two that is a folder, as a full path: the one beside the program, or the one in the folder it was
   started from. If neither is, where the first one would be, for a message to name. */
std::string find_folder(const std::string &relative_to_program, const std::string &relative_to_cwd);
/* the file for the settings of a program ("Studio"), in the user's own folder for such; empty if there is no place */
std::string settings_file(const char *program);

#endif
