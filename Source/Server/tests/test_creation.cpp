/*
 * Item::create_or_log (game/characters/creation.cpp): an item made from a template,
 * or none and a log line naming where it was wanted.
 */
#include "testutil.h"

#include "core/server.h"
#include "app/game.h"

TEST_CASE("creation: create_or_log makes the item, or logs where it failed")
{
    OpenWorld w;
    game().item_pool.init();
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
