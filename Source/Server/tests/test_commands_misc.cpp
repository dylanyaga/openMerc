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
    const int fx = fx_add_effect(FX_TELEPORTMIST, 0, ARENA_X, ARENA_Y, 0).nr();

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
    CHECK(has(god.say("weather 3 fog 100 rain 0"), "Zone 3: new weather")); /* the weakest and the strongest */
    CHECK(has(god.say("weather 3 fog 101"), "a strength outside 0..100."));
}

TEST_CASE("#pktcl, #pktcnt and #init: a god's debugging commands")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    game().command_stats.count(merc_Envelope_move_tag);
    game().packet_stats.count(200, 5000);
    CHECK(has(logged([&] { god.say("pktcl"); }), "cl type "));
    CHECK(has(logged([&] { god.say("pktcnt"); }), "pkt type 200:  5000"));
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

TEST_CASE("commands: a word in quotes keeps its spaces, and ends at the closing quote")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    define_char_template(FIXTURE_CHAR_TEMPLATE - 1, {.name = "Big Bad Rat"});
    CHECK(has(god.say("npclist Big"), "1 templates by that name"));
    CHECK(has(god.say("follow \"Nobody At All\" x"), "Sorry, I cannot find Nobody At All."));
}

TEST_CASE("god and imp steps refuse a character who is not in the game")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character gone = make_player({.name = "Gone", .x = ARENA_X + 3});

    gone->used = USE_EMPTY;
    CHECK(has(god.say("slap " + num(gone)), "is not active."));
    CHECK(has(god.say("sprite " + num(gone) + " 3"), "is not active."));
    CHECK(has(god.say("erase " + num(gone)), "is unused anyway."));
    CHECK(has(god.say("kick " + num(gone)), "is not a player!"));
    CHECK(has(god.say("ggold 0 5"), "No such character."));
    CHECK(has(god.say("raise 0 5"), "No such character."));
    CHECK(has(god.say("password 99999 x"), "Character out of bounds."));
    CHECK(has(god.say("nodesc 0"), "No such character."));
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 5});

    CHECK(has(god.say("nodesc " + num(rat)), "is not a player."));
}

TEST_CASE("#kick: a connected player is logged out, flagged and reported")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Speaker pat({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);

    REQUIRE(pat.c->connection != 0);
    CHECK(has(god.say("kick " + num(pat.c)), "Kicked Pat."));
    CHECK(pat.c->connection == 0);
    CHECK(pat.c->used == USE_NONACTIVE);
    CHECK(pat.c.has(CF_KICKED));
}

TEST_CASE("#who (god and imp): usurped monsters, invisible players below, purple players' areas and the god's thralls")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Speaker imp({.name = "Ivy", .flags = CF_IMP, .x = ARENA_X + 2}, MAXPLAYER - 2);
    Speaker st({.name = "Sam", .flags = CF_STAFF, .x = ARENA_X + 4}, MAXPLAYER - 3);
    make_npc({.name = "Puppet", .flags = CF_USURP, .x = ARENA_X + 6});
    make_player({.name = "Hidden", .flags = CF_GREATERINV | CF_INVISIBLE, .x = ARENA_X + 8});
    make_player({.name = "Purp", .kindred = KIN_MERCENARY | KIN_PURPLE, .x = ARENA_X + 10});
    Character slave = make_npc({.name = "Slave", .x = ARENA_X + 12});

    slave->npc_state.master = god.c.nr();
    const std::string seen = god.say("who");

    CHECK(has(seen, "Puppet"));
    CHECK_FALSE(has(seen, "Hidden"));
    CHECK(has(seen, "Purp"));
    CHECK(has(seen, "Slave"));
    const std::string staff = st.say("who");

    CHECK_FALSE(has(staff, "Puppet"));
    CHECK(has(staff, "--------")); /* a purple player's whereabouts are not told to staff */
    CHECK(has(imp.say("who"), "Puppet"));
}

TEST_CASE("#who (god and imp): a thrall that is gone is no longer among them")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    const Character thrall = make_npc({.name = "Slave", .x = ARENA_X + 12});

    thrall->npc_state.master = god.c.nr();
    REQUIRE(has(god.say("who"), "Slave"));
    game().map.remove(thrall);
    thrall.discard();
    CHECK_FALSE(has(god.say("who"), "Slave"));
}

TEST_CASE("#unique: lists the unique items with who carries each")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    define_item_template(280, {.name = "Sunblade", .flags = IF_UNIQUE, .placement = PL_WEAPON});
    define_item_template(281, {.name = "Plainblade", .placement = PL_WEAPON});
    Item it = carry_item(god.c, Carried::pack, 0, {.name = "x"});

    it->temp = 280;
    CHECK(has(god.say("unique"), "Sunblade                 : Zeus (" + num(god.c) + ")"));
    CHECK_FALSE(has(god.say("unique"), "Plainblade"));
}

TEST_CASE("#info: experience is shortened in thousands and millions")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    pat->points_tot = 250000;
    CHECK(has(god.say("info " + num(pat)), "Pts/need=250K/"));
    pat->points_tot = 150000000;
    CHECK(has(god.say("info " + num(pat)), "Pts/need=150M/"));
}

TEST_CASE("#summon: whoever is facing a way finds the character put there, and an unseen character is not summoned")
{
    struct Row {
        int dir, dx, dy;
    };
    const Row rows[] = {{DX_RIGHT, 1, 0}, {DX_RIGHTUP, 1, -1},  {DX_UP, 0, -1},  {DX_LEFTUP, -1, -1},
                        {DX_LEFT, -1, 0}, {DX_LEFTDOWN, -1, 1}, {DX_DOWN, 0, 1}, {DX_RIGHTDOWN, 1, 1}};

    for (const Row &r : rows) {
        BlankWorld w;
        Speaker god({.name = "Zeus", .flags = CF_GOD});
        Character pat = make_player({.name = "Pat", .x = ARENA_X + 20});

        god.c->dir = r.dir;
        god.say("summon " + num(pat));
        INFO(r.dir);
        CHECK(pat->x == god.c->x + r.dx);
        CHECK(pat->y == god.c->y + r.dy);
    }
}

TEST_CASE("#summon: a character invisible above the speaker is not found")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_GOD});
    Character hidden = make_player({.name = "Hidden", .flags = CF_GREATERINV | CF_INVISIBLE, .x = ARENA_X + 20});

    CHECK(has(imp.say("summon " + num(hidden)), "No such character."));
}

TEST_CASE("#grolminfo and #grolmstart: a living Grolmy is reported and told to move once")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character grolmy = make_npc({.name = "Grolmy", .x = ARENA_X + 3});

    grolmy->temp = CT_GROLMY;
    CHECK(has(god.say("grolminfo"), "Current state=at_home, runs=0,"));
    god.say("grolmstart");
    CHECK(has(god.say("grolminfo"), "Current state=moving_out"));
    CHECK(has(god.say("grolmstart"), "Grolmy is already moving."));
}
