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
 * copy_text and format_text (core/helper.h): strcpy and sprintf into a
 * fixed char array, bounded by its size.
 */
#include "testutil.h"

#include <cstring>

#include "core/server.h"
#include "core/helper.h"

TEST_CASE("text: copy_text and format_text write like strcpy and sprintf when it fits")
{
    char a[16], b[16];

    memset(a, 'x', sizeof(a));
    memset(b, 'x', sizeof(b));
    copy_text(a, "Grolm");
    strcpy(b, "Grolm");
    CHECK(memcmp(a, b, sizeof(a)) == 0); /* the bytes after the end stay */

    memset(a, 'x', sizeof(a));
    memset(b, 'x', sizeof(b));
    format_text(a, "%s %d", "Grolm", 42);
    sprintf(b, "%s %d", "Grolm", 42);
    CHECK(memcmp(a, b, sizeof(a)) == 0);

    copy_text(a, "");
    CHECK(a[0] == 0);
}

TEST_CASE("text: copy_text and format_text cut what doesn't fit")
{
    char a[8];

    copy_text(a, "a long name");
    CHECK(std::string(a) == "a long ");
    format_text(a, "%s!", "a long name");
    CHECK(std::string(a) == "a long ");

    /* the same record as source and destination */
    copy_text(a, a);
    CHECK(std::string(a) == "a long ");
}

TEST_CASE("a line's places: each takes its value, any more the last one, and other percent signs stay")
{
    CHECK(filled("You see %s.", {"Ann"}) == "You see Ann.");
    CHECK(filled("%s gave %s to %s.", {"Ann", "it"}) == "Ann gave it to it.");
    CHECK(filled("100% off, %d%%, %", {"Ann"}) == "100% off, %d%%, %");
    CHECK(filled("%s!", {"%s"}) == "%s!");
    CHECK(filled("%s!", {}) == "%s!");
    CHECK(filled("%s!", {nullptr}) == "!");
}
