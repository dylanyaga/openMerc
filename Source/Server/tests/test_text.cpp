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
