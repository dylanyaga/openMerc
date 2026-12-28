/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Showing a folder in the program somebody looks at files with. */
#ifndef STUDIO_OPEN_FOLDER_H
#define STUDIO_OPEN_FOLDER_H

#include <string>

/* the folder's address, as SDL_OpenURL takes it: file:///home/somebody/my%20game */
std::string folder_url(const std::string &folder);

#endif
