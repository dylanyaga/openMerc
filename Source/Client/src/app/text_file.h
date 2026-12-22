/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The client's text files (merc.toml, layout.toml): read whole, and written so
 * that a full disk or a crash never loses the old one.
 */
#ifndef OPENMERC_TEXT_FILE_H
#define OPENMERC_TEXT_FILE_H

#include <functional>
#include <stdio.h>
#include <string>

/* false: there is no such file */
bool read_text_file(const std::string &name, std::string &text);
/* write() puts the text into a new file beside it, which takes the old one's place only when every byte is written */
bool replace_text_file(const std::string &name, const std::function<void(FILE *)> &write);

#endif
