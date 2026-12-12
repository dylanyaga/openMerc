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
 * Bytes as a quoted string (quote.cpp): " and \ escaped, control and high
 * bytes as \u00XX. Each format says how it writes the escape: JSON (web/)
 * in lowercase hex, TOML (storage/, content/) in uppercase.
 */
#ifndef OPENMERC_QUOTE_H
#define OPENMERC_QUOTE_H

#include <stddef.h>

#include <string>

/* the printf format of an escaped byte, per format */
inline constexpr const char *JSON_ESCAPE = "\\u%04x";
inline constexpr const char *TOML_ESCAPE = "\\u%04X";

/* the n bytes, in quotes */
std::string quote_bytes(const unsigned char *bytes, size_t n, const char *escape_format);

#endif
