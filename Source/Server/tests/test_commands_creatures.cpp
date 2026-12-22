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
 * The # commands that make and move creatures (game/god/god_creatures.cpp,
 * god_build.cpp): #mirror, #thrall, #summon by name, #gargoyle, #grolm,
 * #recall, #temple, #build and #light, said on a blank world.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/commands/chat_command.h"

#include "fixture.h"
#include "command_speaker.h"

TEST_CASE("#mirror: makes a fighter with a player's name and bare skills, who is the player's enemy")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .kindred = KIN_MERCENARY, .skill = 40, .x = ARENA_X + 8});

    define_char_template(CT_MIRROR_GHOST, {.name = "Mirror"});
    pat->any.group = 7; /* a monster never makes an enemy of its own group */
    imp.c->weapon = 12;
    imp.c->armor = 7;
    CHECK(has(imp.say("mirror"), "create mirror-enemy of whom?"));
    CHECK(has(imp.say("mirror 0"), "No such character."));
    const std::string text = imp.say("mirror " + num(pat) + " 5");

    CHECK(has(text, "Mirror of " + num(pat) + " active (bonus: 5)"));
    Character mirror;

    for (Character c : Character::all()) {
        if (c.nr() != pat.nr() && c.nr() != imp.c.nr() && std::string(c->name) == "Pat") {
            mirror = c;
        }
    }
    REQUIRE(mirror);
    CHECK(mirror->skill[SK_HAND][ST_BARE] == 45);
    CHECK(mirror->weapon_bonus == 12);
    CHECK(mirror->armor_bonus == 7);
    REQUIRE(mirror.as_npc());
    CHECK(mirror.as_npc().has_enemy(pat));
}

TEST_CASE("#mirror: only players can be mirrored; nobody and the dead are refused; mirroring oneself says so")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 3});

    define_char_template(CT_MIRROR_GHOST, {.name = "Mirror"});
    CHECK(has(imp.say("mirror 5000"), "No such character."));
    CHECK(has(imp.say("mirror " + num(rat)), "Rat is not a player, and you can't mirror monsters!"));
    CHECK(has(imp.say("mirror " + num(imp.c)), "You want an enemy? Here it is...!"));
}

TEST_CASE("#thrall: makes a harmless, silent copy of a monster that obeys the imp; players and companions are refused")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 6});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    CHECK(has(imp.say("thrall"), "enthrall whom?"));
    CHECK(has(imp.say("thrall 5000"), "No such character."));
    CHECK(has(imp.say("thrall " + num(imp.c)), "You can't enthrall yourself!"));
    CHECK(has(imp.say("thrall " + num(pat)), "Pat is a player, and you can't enthrall players!"));
    CHECK(has(imp.say("thrall " + num(rat)), "Rat was enthralled."));
    Character thrall;

    for (Character c : Character::all()) {
        if (c.nr() != rat.nr() && c.has(CF_THRALL)) {
            thrall = c;
        }
    }
    REQUIRE(thrall);
    CHECK(std::string(thrall->name) == "Rat");
    CHECK(thrall->npc_state.master == imp.c.nr());
    CHECK(thrall.has(CF_SHUTUP));
    CHECK(thrall->any.group == 65536 + imp.c.nr());
    CHECK(thrall->npc.die_at == globals()->ticker + hours(168));
}

TEST_CASE("#thrall and #summon: a name and a rank, or a name and part of a name, find the n-th matching character")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP | CF_GOD});
    Character a = make_npc({.name = "Giant Rat", .x = ARENA_X + 6});
    make_npc({.name = "Giant Bat", .x = ARENA_X + 9});

    CHECK(has(imp.say("summon Giant Rat"), "Giant Rat was summoned."));
    CHECK(abs(a->x - imp.c->x) <= 2);
    CHECK(has(imp.say("summon Giant Bat 2"), "Only found 1 Giant Bat."));
    CHECK(has(imp.say("summon Giant Zzz"), "Couldn't find a Giant Zzz."));
    CHECK(has(imp.say("thrall Giant Zzz"), "Couldn't find a Giant Zzz."));
    CHECK(has(imp.say("thrall Giant 99"), "No such rank: 99"));
    CHECK(has(imp.say("thrall Giant Bat"), "Giant Bat was enthralled."));
}

TEST_CASE("#gargoyle and #grolm: an imp starts playing a new gargoyle or grolm, and gets back with #exit")
{
    struct Row {
        const char *command, *name;
        int temp;
    };
    for (const Row &r : {Row{"gargoyle", "Gargoyle", CT_GARGOYLE}, Row{"grolm", "Grolm", CT_GROLM}}) {
        BlankWorld w;
        Speaker imp({.name = "Ivy", .flags = CF_IMP, .x = ARENA_X + 10});

        INFO(std::string(r.command));
        define_char_template(r.temp, {.name = r.name});
        world.char_templates[r.temp].x = ARENA_X; /* where it appears */
        world.char_templates[r.temp].y = ARENA_Y;
        imp.say(r.command);

        Character body;

        for (Character c : Character::all()) {
            if (c->temp == r.temp) {
                body = c;
            }
        }
        REQUIRE(body);
        CHECK(body.has(CF_USURP));
        CHECK(body->any.usurped_by == imp.c.nr());
        CHECK(body->connection == imp.ear.nr);
        CHECK(imp.c.has(CF_CCP));

        char line[] = "exit";

        body.command(line);
        CHECK_FALSE(imp.c.has(CF_CCP));
        CHECK(imp.c->connection == imp.ear.nr);
    }
}

TEST_CASE("#temple and #recall: an imp goes to the imps' temple or to the temple square")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});

    imp.say("temple");
    CHECK(abs(imp.c->x - 800) <= 2);
    CHECK(abs(imp.c->y - 800) <= 2);
    imp.say("recall");
    CHECK(abs(imp.c->x - 512) <= 2);
    CHECK(abs(imp.c->y - 512) <= 2);
}

TEST_CASE("#light: a creator has every light of the map recomputed from the lamps that shine")
{
    BlankWorld w;
    Speaker c({.name = "Cleo", .flags = CF_GOD | CF_CREATOR});
    Item lamp = make_item({.name = "lamp", .x = ARENA_X + 20, .y = ARENA_Y});

    lamp->light[0] = 100; /* nobody told the map */
    Tile::at(ARENA_X - 20, ARENA_Y)->light = 77;
    CHECK(c.say("light").empty());
    CHECK(Tile::at(ARENA_X + 20, ARENA_Y)->light >= 100);
    CHECK(Tile::at(ARENA_X - 20, ARENA_Y)->light == 0);
}

TEST_CASE("#build: a creator starts build mode with the pack kept by a holder, and #build 0 ends it")
{
    BlankWorld w;
    Speaker c({.name = "Cleo", .flags = CF_GOD | CF_CREATOR});

    define_char_template(1, {.name = "holder"});
    Item mine = carry_item(c.c, Carried::pack, 0, {.name = "gem"});

    c.say("build 0");
    CHECK(c.c.has(CF_BUILDMODE));
    CHECK(c.c->player.companion != 0);
    Character holder(c.c->player.companion);

    CHECK(std::string(holder->name) == "Cleo's holder");
    CHECK(holder->item[0] == (unsigned)mine.nr());
    c.say("build 0");
    CHECK_FALSE(c.c.has(CF_BUILDMODE));
}
