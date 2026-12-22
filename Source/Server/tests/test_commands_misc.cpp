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
 * The rest of the # commands' rules: the words that stop the search (guards),
 * the effect list, the zones' weather, the gods' debugging switches, the
 * enemy list and what #info adds about a purple player.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "game/commands/chat_command.h"
#include "game/effects/effect_kind.h"

#include "fixture.h"
#include "command_speaker.h"

namespace {

std::string num(Character c)
{
    return std::to_string(c.nr());
}

} // namespace

TEST_CASE("commands: a word that stops the search is unknown, whoever says it")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    for (const char *word : {"eras", "passwor", "peras", "rac", "rais", "s", "u"}) {
        INFO(word);
        CHECK(has(god.say(word), std::string("Unknown command #") + word));
    }
}

TEST_CASE("#effect: each effect is listed with its number and kind")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    const int fx = fx_add_effect(FX_TELEPORTMIST, 0, ARENA_X, ARENA_Y, 0);

    REQUIRE(fx != 0);
    const std::string text = god.say("effect");

    CHECK(has(text, std::to_string(fx) + ": "));
}

TEST_CASE("#weather: lists each zone with what lies over it, and gives a zone weather by kind and strength")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Zone z;

    z.id = 3;
    z.name = "heath";
    z.effects = {{ZE_FOG, 40}};
    game().zones.list.push_back(z);
    CHECK(has(god.say("weather"), "zone 3 heath: fog 40"));
    CHECK(has(god.say("weather 3 fog 150"), "Unknown weather 'fog' or a strength outside 0..100."));
    CHECK(has(god.say("weather 3 hail 20"), "Unknown weather 'hail' or a strength outside 0..100."));
    CHECK(has(god.say("weather 3 fog"), "Say #weather <zone> clear, or the kinds and strengths."));
    CHECK(has(god.say("weather 3 fog 90 rain 10"), "Zone 3: new weather for three game hours."));
    CHECK(has(god.say("weather"), "min left"));
    CHECK(has(god.say("weather 3 clear"), "Zone 3: new weather"));
}

TEST_CASE("#diffi, #pktcl, #pktcnt and #init: a god's debugging commands")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    CHECK(god.say("diffi 30").empty());
    CHECK(god.say("pktcl").empty());
    CHECK(god.say("pktcnt").empty());
    CHECK(has(god.say("init"), "Done."));
}

TEST_CASE("#enemy with a monster alone: lists its enemies, or none")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 3});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 5});

    rat->any.group = 1;
    const std::string none = imp.say("enemy " + num(rat));

    CHECK(has(none, "Enemies of Rat:"));
    CHECK(has(none, "-none-"));
    imp.say("enemy " + num(rat) + " " + num(pat));
    CHECK(has(imp.say("enemy " + num(rat)), "  Pat"));
}

TEST_CASE("#info: a purple player's last attack is told, to an imp with the victim's name")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Speaker st({.name = "Sam", .flags = CF_STAFF, .x = ARENA_X + 3}, MAXPLAYER - 2);
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 5});
    Character victim = make_player({.name = "Vic", .x = ARENA_X + 7});

    pat->kindred |= KIN_PURPLE;
    globals()->ticker = 100000;
    pat->player.attack_time = globals()->ticker - minutes(10);
    pat->player.attack_victim = victim.nr();
    CHECK(has(imp.say("info " + num(pat)), ", against Vic."));
    const std::string staff = st.say("info " + num(pat));

    CHECK(has(staff, "Last PvP attack:"));
    CHECK_FALSE(has(staff, "against"));
}
