/*
 * God commands (god.cpp) and other small rules of the game.
 */
#include "testutil.h"

#include "core/server.h"
#include "core/funcs.h"

#include <string.h>

TEST_CASE("#sprite: sets 0-31 except 14 (world graphics, not a character)")
{
    OpenWorld w;
    int npc = first_npc();
    REQUIRE(npc);
    int before = world.chars[npc].sprite;

    god_spritechange(1, npc, 14);
    CHECK(v(world.chars[npc].sprite) == before);
    god_spritechange(1, npc, 32);
    CHECK(v(world.chars[npc].sprite) == before);
    god_spritechange(1, npc, -1);
    CHECK(v(world.chars[npc].sprite) == before);

    god_spritechange(1, npc, 13);
    CHECK(v(world.chars[npc].sprite) == 13 * 1024 + 2000);
    god_spritechange(1, npc, 31);
    CHECK(v(world.chars[npc].sprite) == 31 * 1024 + 2000);
    god_spritechange(1, npc, 0);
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
        god_create(god, nr);
    }
    CHECK(memcmp(&before, &world.chars[god], sizeof(before)) == 0);

    god_create(god, IT_HEALPOTION);
    CHECK(memcmp(&before, &world.chars[god], sizeof(before)) != 0);
}

TEST_CASE("#shutup: a number past the characters changes nothing and reads no record")
{
    OpenWorld w;
    const int speaker = 1;
    world.chars[speaker].flags &= ~(CF_IMP | CF_GOD);
    struct character before = world.chars[speaker];

    god_shutup(speaker, MAXCHARS);
    god_shutup(speaker, MAXCHARS + 1000);
    god_shutup(speaker, -5);
    CHECK(memcmp(&before, &world.chars[speaker], sizeof(before)) == 0);

    god_shutup(speaker, 1344);
    CHECK((world.chars[1344].flags & CF_SHUTUP) != 0);
}
