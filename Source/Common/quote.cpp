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
#include <string.h>

#include "Common/quote.h"

std::string quote_bytes(const unsigned char *bytes, size_t n, const char *escape_format)
{
    std::string out = "\"";
    const char *percent = strchr(escape_format, '%');
    const std::string prefix(escape_format, percent ? (size_t)(percent - escape_format) : strlen(escape_format));
    const char *digits = strchr(escape_format, 'X') ? "0123456789ABCDEF" : "0123456789abcdef";

    for (size_t i = 0; i < n; i++) {
        unsigned char c = bytes[i];

        if (c == '"' || c == '\\') {
            out += '\\';
            out += (char)c;
        } else if (c < 0x20 || c >= 0x7f) {
            /* the format is the prefix, then the byte as four hex digits (%04x or %04X) */
            out += prefix;
            out += "00";
            out += digits[c >> 4];
            out += digits[c & 15];
        } else {
            out += (char)c;
        }
    }
    return out + "\"";
}
