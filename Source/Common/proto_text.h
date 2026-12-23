/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Text into a message's fixed array. */
#pragma once

#include <stddef.h>

/* as much of it as fits, always ended (byte by byte: strnlen warns about a literal shorter than the array) */
template <size_t N> void put_text(char (&dst)[N], const char *src)
{
    size_t n = 0;

    while (n + 1 < N && src[n]) {
        dst[n] = src[n];
        n++;
    }
    dst[n] = 0;
}
