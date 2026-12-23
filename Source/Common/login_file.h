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
 * A player's login file (*.moa), as the client reads it: the character's number, the two login keys, the name and the
 * number of the template they were made from. 56 bytes, little-endian. Whoever has it can play the character.
 */
#ifndef OPENMERC_COMMON_LOGIN_FILE_H
#define OPENMERC_COMMON_LOGIN_FILE_H

#include <cstdint>
#include <string>

inline constexpr size_t LOGIN_FILE_NAME = 40;
inline constexpr size_t LOGIN_FILE_BYTES = 4 + 4 + 4 + LOGIN_FILE_NAME + 4;

inline std::string login_file(uint32_t character, uint32_t key1, uint32_t key2, const std::string &name,
                              uint32_t made_from)
{
    std::string out;
    const auto number = [&out](uint32_t v) {
        for (int shift = 0; shift < 32; shift += 8) {
            out += (char)(unsigned char)(v >> shift);
        }
    };
    std::string text = name.substr(0, LOGIN_FILE_NAME - 1);

    text.resize(LOGIN_FILE_NAME); /* NULs to the end */
    number(character);
    number(key1);
    number(key2);
    out += text;
    number(made_from);
    return out;
}

#endif
