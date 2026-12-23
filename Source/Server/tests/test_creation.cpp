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
 * Item::create_or_log (game/characters/creation.cpp): an item made from a template,
 * or none and a log line naming where it was wanted.
 */
#include "testutil.h"

#include "core/server.h"
#include "fixture.h"

TEST_CASE("creation: create_or_log makes the item, or logs where it failed")
{
    BlankWorld w;

    define_item_template(IT_BLANK, {.name = "blank"});
    {
        LogTo log("create.log");

        Item made = Item::create_or_log(IT_BLANK, "made here");
        REQUIRE(made);
        CHECK(v(made->temp) == IT_BLANK);

        CHECK(!Item::create_or_log(0, "a test"));
        CHECK(!Item::create_or_log(MAXTITEM, "the end"));
    }
    std::string text = read_file("create.log");
    CHECK(text.find("made here") == std::string::npos);
    CHECK(text.find("god_create_item failed in a test\n") != std::string::npos);
    CHECK(text.find("god_create_item failed in the end\n") != std::string::npos);
}
