/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Finding text in the lists whatever its case: the filter boxes compare in lower case. */
#ifndef STUDIO_TEXT_SEARCH_H
#define STUDIO_TEXT_SEARCH_H

#include <cctype>
#include <string>

inline std::string lower_text(std::string s)
{
    for (char &c : s) {
        c = (char)std::tolower((unsigned char)c);
    }
    return s;
}

/* `want` is in lower case already: a list asks for every row */
inline bool has_text(const std::string &text, const std::string &want)
{
    return lower_text(text).find(want) != std::string::npos;
}

#endif
