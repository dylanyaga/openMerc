/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the content files say about a sprite when it is renamed. */
#ifndef STUDIO_CONTENT_RENAME_H
#define STUDIO_CONTENT_RENAME_H

#include <functional>
#include <string>

/* A sprite, with all its pictures, is called something else in the content files, the backups of earlier saves too (else
   one could not be restored any more). Only the names change, on the disk: what is edited and not saved stays so.
   `rename` gives the sprite itself the name, after the files have it: if it fails they get the old one back. */
bool rename_in_content(const std::string &content, const std::string &from, const std::string &to,
                       const std::function<bool(std::string &err)> &rename, std::string &err);

#endif
