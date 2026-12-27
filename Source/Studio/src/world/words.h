/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* How messages are worded. */
#pragma once

#include <cctype>
#include <cstddef>
#include <string>

/* "1 file", "2 files"; `one` takes an s for more than one */
inline std::string counted(size_t n, const std::string &one)
{
    return std::to_string(n) + " " + one + (n == 1 ? "" : "s");
}

/* a text that begins a line of its own: the checks shared with the server word theirs to follow a file's name */
inline std::string capitalised(std::string text)
{
    if (!text.empty()) {
        text[0] = (char)toupper((unsigned char)text[0]);
    }
    return text;
}
