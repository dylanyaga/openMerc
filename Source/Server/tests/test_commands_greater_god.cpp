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
 * The greater gods' and the gods' debugging # commands (game/commands/greater_god.cpp,
 * god_debug.cpp), said on a blank world.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "game/session/passwords.h"
#include "app/game.h"
#include "game/commands/chat_command.h"

#include "fixture.h"
#include "command_speaker.h"

TEST_CASE("greater god commands: a god who is no greater god does not know them")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    for (const char *line :
         {"creator 1", "greatergod 1", "greaterinv 1", "lookdepot 1", "lookequip 1", "lookinv 1", "steal 1 2"}) {
        INFO(line);
        CHECK(has(god.say(line), "Unknown command #"));
    }
}

TEST_CASE("#creator, #greatergod and #greaterinv: a greater god toggles each flag")
{
    BlankWorld w;
    Speaker gg({.name = "Zeus", .flags = CF_GOD | CF_GREATERGOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    CHECK(has(gg.say("creator " + num(pat)), "Set creator on Pat to on."));
    CHECK(pat.has(CF_CREATOR));
    CHECK(has(gg.say("greatergod " + num(pat)), "Set greater god on Pat to on."));
    CHECK(pat.has(CF_GREATERGOD));
    CHECK(has(gg.say("greaterinv " + num(pat)), "Set greater inv on Pat to on."));
    CHECK(pat.has(CF_GREATERINV));
    CHECK(has(gg.say("greaterinv " + num(pat)), "Set greater inv on Pat to off."));
}

TEST_CASE("#greaterinv: on oneself it also makes one invisible")
{
    BlankWorld w;
    Speaker gg({.name = "Zeus", .flags = CF_GOD | CF_GREATERGOD});

    CHECK(has(gg.say("greaterinv " + num(gg.c)), "Set greater inv & invisible on Zeus to on."));
    CHECK(gg.c.has(CF_INVISIBLE));
}

TEST_CASE("#lookinv, #lookequip, #lookdepot: list a player's items by number, with a count")
{
    BlankWorld w;
    Speaker gg({.name = "Zeus", .flags = CF_GOD | CF_GREATERGOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    Item bag = carry_item(pat, Carried::pack, 2, {.name = "gem"});
    Item sword = carry_item(pat, Carried::worn, 0, {.name = "blade"});
    Item stored = make_item({.name = "ring", .x = ARENA_X + 10, .y = ARENA_Y});

    pat->depot[0] = stored.nr();
    const std::string inv = gg.say("lookinv " + num(pat));

    CHECK(has(inv, "Inventory contents for : Pat"));
    CHECK(has(inv, std::to_string(bag.nr()) + ": gem"));
    CHECK(has(inv, "Total : 1 items."));
    const std::string eq = gg.say("lookequip " + num(pat));

    CHECK(has(eq, "Equipment for : Pat"));
    CHECK(has(eq, std::to_string(sword.nr()) + ": blade"));
    const std::string dep = gg.say("lookdepot " + num(pat));

    CHECK(has(dep, "Depot contents for : Pat"));
    CHECK(has(dep, std::to_string(stored.nr()) + ": ring"));
    CHECK(has(gg.say("lookinv 0"), "Bad character: 0!"));
}

TEST_CASE("#steal: moves an item from a player's backpack, worn items or depot into the greater god's backpack")
{
    BlankWorld w;
    Speaker gg({.name = "Zeus", .flags = CF_GOD | CF_GREATERGOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    Item bag = carry_item(pat, Carried::pack, 2, {.name = "gem"});
    Item sword = carry_item(pat, Carried::worn, 0, {.name = "blade"});

    CHECK(has(gg.say("steal " + num(pat) + " 9999"), "Item not found."));
    CHECK(has(gg.say("steal " + num(pat) + " " + std::to_string(bag.nr())), "You stole"));
    CHECK(pat->item[2] == 0u);
    pat->flags &= ~CF_UPDATE;
    CHECK(has(gg.say("steal " + num(pat) + " " + std::to_string(sword.nr())), "You stole"));
    CHECK(pat->worn[0] == 0u);
    CHECK(pat.has(CF_UPDATE)); /* its bonus goes with it */
    Item stored = make_item({.name = "ring", .x = ARENA_X + 10, .y = ARENA_Y});

    pat->depot[4] = (unsigned)stored.nr();
    CHECK(has(gg.say("steal " + num(pat) + " " + std::to_string(stored.nr())), "You stole"));
    CHECK(pat->depot[4] == 0u);
    for (Item it : {bag, sword, stored}) {
        CHECK(it->carried == (unsigned)gg.c.nr());
    }

    bool has_gem = false;

    for (auto [slot, it] : gg.c.inventory()) {
        has_gem = has_gem || it.nr() == bag.nr();
    }
    CHECK(has_gem);
    CHECK(has(gg.say("steal 0 5"), "Bad character: 0!"));
}

TEST_CASE("#stat: the counts and the world flags")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    god.say("looting");
    const std::string text = god.say("stat");

    CHECK(has(text, "items: "));
    CHECK(has(text, "chars: "));
    CHECK(has(text, "effes: "));
    CHECK(has(text, "mayhem=no, looting=yes, close=no, cap=no, speedy=no"));
}

TEST_CASE("#closeenemy, #speedy and #prof: each switches its flag")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    CHECK(has(god.say("closeenemy"), "Set close enemy to on."));
    CHECK((globals()->flags & GF_CLOSEENEMY) != 0);
    CHECK(has(god.say("speedy"), "Set speedy to on."));
    CHECK((globals()->flags & GF_SPEEDY) != 0);
    CHECK(has(god.say("prof"), "Set prof on Zeus to on."));
    CHECK(god.c.has(CF_PROF));
}

TEST_CASE("#effect: lists the effects in use, none on a blank world")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    CHECK(god.say("effect").empty());
}

TEST_CASE("#weather: a zone that does not exist is refused, and the list names the season")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    CHECK(has(god.say("weather"), "It is "));
    CHECK(has(god.say("weather 99999 clear"), "There is no zone 99999."));
}
