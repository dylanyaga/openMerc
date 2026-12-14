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
 * Bytes as a quoted string (quote.h).
 */
#include <stdio.h>

#include "Common/quote.h"

std::string quote_bytes(const unsigned char *bytes, size_t n, const char *escape_format)
{
    std::string out = "\"";
    char buf[8];

    for (size_t i = 0; i < n; i++) {
        unsigned char c = bytes[i];

        if (c == '"' || c == '\\') {
            out += '\\';
            out += (char)c;
        } else if (c < 0x20 || c >= 0x7f) {
            snprintf(buf, sizeof(buf), escape_format, c);
            out += buf;
        } else {
            out += (char)c;
        }
    }
    return out + "\"";
}
