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
 * Finding a character: by name (game/characters/lookup.cpp), by what a
 * command was given (a name, a number, "self", nothing), and in one's group
 * (game/characters/do.cpp).
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "game/characters/do.h"

#include "fixture.h"

TEST_CASE("finding by name: the whole name or its beginning, two letters at least, small or capital")
{
    BlankWorld w;
    Character ann = make_player({.name = "Annabel"});

    for (const char *name : {"Annabel", "annabel", "ANNABEL", "An", "aNNab"}) {
        INFO("looking for ", name);
        CHECK(Character::find(name) == ann);
    }
    for (const char *name : {"", "A", "Annabell", "nnabel", "Bob", "Annabel "}) {
        INFO("looking for ", name);
        CHECK_FALSE(Character::find(name));
    }
}

TEST_CASE("finding by name: the whole name first, then players who are there, players who are not, and NPCs")
{
    BlankWorld w;
    Character npc = make_npc({.name = "Annfoo"}), npc2 = make_npc({.name = "Annfoo2", .x = ARENA_X + 2});
    Character away = make_player({.name = "Annbar", .x = ARENA_X + 4});
    Character away2 = make_player({.name = "Annbar2", .x = ARENA_X + 6});
    Character here = make_player({.name = "Annbaz", .x = ARENA_X + 8});
    Character here2 = make_player({.name = "Annbaz2", .x = ARENA_X + 10});
    Character played = make_npc({.name = "Annqux", .flags = CF_USURP, .x = ARENA_X + 12});

    REQUIRE(npc.nr() < away.nr());
    REQUIRE(away.nr() < here.nr());
    away->x = away2->x = 0;
    away->used = USE_NONACTIVE;
    CHECK(Character::find("Ann") == here); /* the first of its kind */
    CHECK(Character::find("Annfoo") == npc);
    CHECK(Character::find("Annbar2") == away2);
    CHECK(Character::find("Annqux") == played);
    here->used = USE_EMPTY;
    CHECK(Character::find("Ann") == here2);
    here2->flags |= CF_BODY;                 /* a body has no name to find */
    CHECK(Character::find("Ann") == played); /* a played monster is a player */
    CHECK_FALSE(Character::find("Annbaz2"));
    played->x = 0;
    CHECK(Character::find("Ann") == away);
    away->used = away2->used = played->used = USE_EMPTY;
    CHECK(Character::find("Ann") == npc);
    npc->used = USE_EMPTY;
    CHECK(Character::find("Ann") == npc2);
}

TEST_CASE("whom a command means: a name, a number of a character there can be, or oneself")
{
    BlankWorld w;
    Character ann = make_player({.name = "Ann"}), bob = make_player({.name = "Bob", .x = ARENA_X + 2});
    const struct {
        const char *text;
        int by_ann, by_nobody; /* asked as the server's console does */
    } rows[] = {{nullptr, ann.nr(), 0},
                {"", ann.nr(), 0},
                {"self", ann.nr(), 0},
                {"SELF", ann.nr(), 0},
                {"Bob", bob.nr(), bob.nr()},
                {"bo", bob.nr(), bob.nr()},
                {"Carl", 0, 0},
                {"0", 0, 0},
                {"1", 1, 1},
                {"17x", 17, 17},
                {"-5", 0, 0},
                {"8191", MAXCHARS - 1, MAXCHARS - 1},
                {"8192", 0, 0},
                {"99999999999999999999", 0, 0}};

    REQUIRE(MAXCHARS == 8192);
    for (const auto &r : rows) {
        INFO("the argument ", r.text ? r.text : "(none)");
        CHECK(ann.char_from_arg(r.text) == r.by_ann);
        CHECK(dbatoi(r.text) == r.by_nobody);
    }
}

TEST_CASE("a group: whoever is on one's list, in any of its places")
{
    BlankWorld w;
    Character ann = make_player({.name = "Ann"}), bob = make_player({.name = "Bob", .x = ARENA_X + 2});

    CHECK_FALSE(ann.has_in_group(bob));
    for (int n = 0; n < GROUP_MEMBERS; n++) {
        INFO("place ", n);
        ann->player.group_members[n] = bob.nr();
        CHECK(ann.has_in_group(bob));
        CHECK_FALSE(bob.has_in_group(ann));
        ann->player.group_members[n] = 0;
    }
    CHECK_FALSE(ann.has_in_group(bob));
}
