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

#include <algorithm>
#include <cctype>
#include <sstream>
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

/* the names of sprites are searched by words: neither their order nor upper case nor _ matters */
inline std::string search_text(std::string text)
{
    std::ranges::replace(text, '_', ' ');
    return lower_text(text);
}

/* whether every word that was typed is in the text, which is a search_text() already */
inline bool has_words(const std::string &text, const std::string &typed)
{
    std::istringstream words(search_text(typed));

    for (std::string word; words >> word;) {
        if (text.find(word) == std::string::npos) {
            return false;
        }
    }
    return true;
}

#endif
