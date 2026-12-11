/*
 * Bytes as a quoted string (quote.h).
 */
#include <stdio.h>

#include "core/quote.h"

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
