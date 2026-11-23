/*
 * The skill use table (skill_driver.cpp).
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "game/skills/skills.h"

void skill_light(int cn);
void skill_repair(int cn);
void skill_warcry(int cn);

TEST_CASE("skills: spells need magic, repair and warcry don't")
{
    REQUIRE(skill_use(SK_LIGHT));
    CHECK(skill_use(SK_LIGHT)->use == skill_light);
    CHECK(skill_use(SK_LIGHT)->magic);
    REQUIRE(skill_use(SK_REPAIR));
    CHECK(skill_use(SK_REPAIR)->use == skill_repair);
    CHECK_FALSE(skill_use(SK_REPAIR)->magic);
    REQUIRE(skill_use(SK_WARCRY));
    CHECK(skill_use(SK_WARCRY)->use == skill_warcry);
    CHECK_FALSE(skill_use(SK_WARCRY)->magic);
}

TEST_CASE("skills: passive skills explain themselves; others can't be used")
{
    for (int nr : {SK_REGEN, SK_REST, SK_MEDIT}) {
        REQUIRE(skill_use(nr));
        CHECK(std::string(skill_use(nr)->note).find("stand still") != std::string::npos);
    }
    for (int nr : {SK_DAGGER, SK_SWORD, SK_AXE, SK_STAFF, SK_TWOHAND, SK_SURROUND}) {
        REQUIRE(skill_use(nr));
        CHECK(std::string(skill_use(nr)->note).find("when you fight") != std::string::npos);
    }
    CHECK(skill_use(SK_HAND) == nullptr);
    CHECK(skill_use(SK_BARTER) == nullptr);
    CHECK(skill_use(SK_WARCRY2) == nullptr);
    CHECK(skill_use(-1) == nullptr);
}
