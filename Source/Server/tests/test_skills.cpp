/*
 * The abilities (game/skills/ability.h) and the table mapping skill
 * numbers to them (skill_driver.cpp).
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "game/skills/ability.h"

TEST_CASE("skills: spells need magic, repair and warcry don't")
{
    for (int nr : {SK_LIGHT, SK_PROTECT, SK_ENHANCE, SK_BLESS, SK_CURSE, SK_IDENT, SK_BLAST, SK_RECALL, SK_STUN,
                   SK_DISPEL, SK_WIMPY, SK_HEAL, SK_GHOST, SK_MSHIELD}) {
        INFO("skill ", nr);
        REQUIRE(ability(nr));
        CHECK(ability(nr)->magic());
        CHECK(spell(nr) == ability(nr));
    }
    for (int nr : {SK_REPAIR, SK_WARCRY}) {
        INFO("skill ", nr);
        REQUIRE(ability(nr));
        CHECK_FALSE(ability(nr)->magic());
        CHECK(dynamic_cast<const Skill *>(ability(nr)) != nullptr);
        CHECK(dynamic_cast<const PassiveSkill *>(ability(nr)) == nullptr);
        CHECK(spell(nr) == nullptr);
    }
}

TEST_CASE("skills: passive skills explain themselves; others can't be used")
{
    auto note = [](int nr) {
        const PassiveSkill *p = dynamic_cast<const PassiveSkill *>(ability(nr));
        REQUIRE(p);
        CHECK_FALSE(p->magic());
        return std::string(p->note());
    };
    for (int nr : {SK_REGEN, SK_REST, SK_MEDIT}) {
        CHECK(note(nr).find("stand still") != std::string::npos);
    }
    for (int nr : {SK_DAGGER, SK_SWORD, SK_AXE, SK_STAFF, SK_TWOHAND, SK_SURROUND}) {
        CHECK(note(nr).find("when you fight") != std::string::npos);
    }
    CHECK(note(SK_LOCK).find("lock-pick") != std::string::npos);
    CHECK(note(SK_IMMUN).find("evil spells") != std::string::npos);
    CHECK(note(SK_CONCEN).find("cast spells") != std::string::npos);
    CHECK(ability(SK_HAND) == nullptr);
    CHECK(ability(SK_BARTER) == nullptr);
    CHECK(ability(SK_WARCRY2) == nullptr);
    CHECK(ability(-1) == nullptr);
    CHECK(spell(SK_HAND) == nullptr);
}
