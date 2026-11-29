/*
 * God commands (god.cpp) and other small rules of the game.
 */
#include "testutil.h"

#include "core/server.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "app/game.h"
#include "core/helper.h"
#include "game/god/god.h"

TEST_CASE("#sprite: sets 0-31 except 14 (world graphics, not a character)")
{
    OpenWorld w;
    int npc = first_npc();
    REQUIRE(npc);
    int before = world.chars[npc].sprite;

    god_spritechange(Character(1), Character(npc), 14);
    CHECK(v(world.chars[npc].sprite) == before);
    god_spritechange(Character(1), Character(npc), 32);
    CHECK(v(world.chars[npc].sprite) == before);
    god_spritechange(Character(1), Character(npc), -1);
    CHECK(v(world.chars[npc].sprite) == before);

    god_spritechange(Character(1), Character(npc), 13);
    CHECK(v(world.chars[npc].sprite) == 13 * 1024 + 2000);
    god_spritechange(Character(1), Character(npc), 31);
    CHECK(v(world.chars[npc].sprite) == 31 * 1024 + 2000);
    god_spritechange(Character(1), Character(npc), 0);
    CHECK(v(world.chars[npc].sprite) == 2000);
}

TEST_CASE("death cries: Grolms and Gargoyles by what they look like, the rest by their sound group")
{
    OpenWorld w;
    int npc = first_npc();
    REQUIRE(npc);

    world.chars[npc].sound = 0;
    world.chars[npc].sprite = 2000 + 10 * 1024; // a Grolm
    CHECK(Character(npc).death_cry() == 17);
    world.chars[npc].sprite = 2000 + 16 * 1024 + 5; // a Gargoyle (any frame)
    CHECK(Character(npc).death_cry() == 18);
    world.chars[npc].sprite = 2000 + 3 * 1024; // anything else
    CHECK(Character(npc).death_cry() == 2);
    world.chars[npc].sound = 256;
    CHECK(Character(npc).death_cry() == 258);
}

TEST_CASE("#create: a number past the item templates is refused")
{
    OpenWorld w;
    const int god = 1;
    world.chars[god].flags |= CF_GOD;
    struct character before = world.chars[god];

    for (int nr : {MAXTITEM, MAXTITEM + 1, MAXITEM - 1}) {
        god_create(Character(god), nr);
    }
    CHECK(memcmp(&before, &world.chars[god], sizeof(before)) == 0);

    god_create(Character(god), IT_HEALPOTION);
    CHECK(memcmp(&before, &world.chars[god], sizeof(before)) != 0);
}

TEST_CASE("#shutup: a number past the characters changes nothing and reads no record")
{
    OpenWorld w;
    const int speaker = 1;
    world.chars[speaker].flags &= ~(CF_IMP | CF_GOD);
    struct character before = world.chars[speaker];

    god_shutup(Character(speaker), Character(MAXCHARS));
    god_shutup(Character(speaker), Character(MAXCHARS + 1000));
    god_shutup(Character(speaker), Character(-5));
    CHECK(memcmp(&before, &world.chars[speaker], sizeof(before)) == 0);

    god_shutup(Character(speaker), Character(1344));
    CHECK((world.chars[1344].flags & CF_SHUTUP) != 0);
}

TEST_CASE("special items: a long template name is cut to fit, the description keeps it whole")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    /* "Shining " + 37 characters + " of the Weasel" is 59: more than a name holds */
    snprintf(world.item_templates[IT_TITANIUM_HELMET].name, sizeof(world.item_templates[IT_TITANIUM_HELMET].name), "%s",
             "Exceedingly Long Titanium Helmet Name");
    for (int k = 0; k < 40; k++) {
        int in = create_special_item(IT_TITANIUM_HELMET);
        REQUIRE(in);
        const struct item &it = world.items[in];
        std::string desc(it.description, strnlen(it.description, sizeof(it.description)));
        REQUIRE(desc.size() > 3);
        std::string full = desc.substr(2, desc.size() - 3); /* "A <full>." */
        std::string name(it.name, strnlen(it.name, sizeof(it.name)));
        std::string ref(it.reference, strnlen(it.reference, sizeof(it.reference)));
        CHECK(name.size() < sizeof(it.name)); /* NUL-terminated inside the field */
        CHECK(ref.size() < sizeof(it.reference));
        std::string want = full.substr(0, sizeof(it.name) - 1);
        CHECK(ref == want);
        want[0] = toupper(want[0]);
        CHECK(name == want);
    }
}
