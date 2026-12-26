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
 * The gods' # commands (game/commands/god.cpp and the god_* steps they call),
 * said by a god on a blank world.
 */
#include "testutil.h"

#include <unistd.h>

#include <string>

#include "core/server.h"
#include "game/session/passwords.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/commands/chat_command.h"
#include "game/items/item_data.h"

#include "fixture.h"
#include "world_rules.h"
#include "command_speaker.h"

namespace {

constexpr int GEM = 100; /* a template number of the test's own */

} // namespace

TEST_CASE("god commands: an imp does not know them")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});

    for (const char *line : {"black 1", "cap 5", "create 5", "erase 1", "ggold 1 5", "god 1", "perase 1", "skill 1 a 5",
                             "staff 1", "summon 1", "tavern", "unique", "lower 1 5", "looting", "mayhem"}) {
        INFO(line);
        CHECK(has(imp.say(line), "Unknown command #"));
    }
}

TEST_CASE("#black, #golden, #god, #imp, #safe, #immortal: a god toggles each flag and is told which way")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    CHECK(has(god.say("black " + num(pat)), "Set black list on Pat to on."));
    CHECK(pat.has(CF_BLACK));
    CHECK(has(god.say("black " + num(pat)), "Set black list on Pat to off."));
    CHECK_FALSE(pat.has(CF_BLACK));
    CHECK(has(god.say("golden " + num(pat)), "Set golden list on Pat to on."));
    CHECK(pat.has(CF_GOLDEN));
    CHECK(has(god.say("god " + num(pat)), "Set god on Pat to on."));
    CHECK(pat.has(CF_GOD));
    CHECK(has(god.say("imp " + num(pat)), "Set imp on Pat to on."));
    CHECK(pat.has(CF_IMP));
    CHECK(has(god.say("safe " + num(pat)), "Set safe on Pat to on."));
    CHECK(pat.has(CF_SAFE));
    CHECK(has(god.say("immortal " + num(pat)), "Set immortal on Pat to on."));
    CHECK(pat.has(CF_IMMORTAL));
}

TEST_CASE("#staff: the flag moves the temple and tavern home: staff, purple or ordinary")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    god.say("staff " + num(pat));
    CHECK(pat.has(CF_STAFF));
    CHECK(pat->temple_x == 813);
    CHECK(pat->temple_y == 165);
    CHECK(pat->tavern_x == 813);
    god.say("staff " + num(pat));
    CHECK_FALSE(pat.has(CF_STAFF));
    CHECK(pat->temple_x == 512);
    CHECK(pat->temple_y == 512);
    pat->kindred |= KIN_PURPLE;
    god.say("staff " + num(pat));
    CHECK(pat->temple_x == 558);
    CHECK(pat->temple_y == 542);
}

TEST_CASE("#purple: toggles a player's purple status; leaving it resets the temple and the last attack")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    CHECK(has(god.say("purple " + num(pat)), "Pat purple: on."));
    CHECK(pat.is_purple());
    CHECK(pat->temple_x == 558);
    pat->player.attack_time = 77;
    CHECK(has(god.say("purple " + num(pat)), "Pat purple: off."));
    CHECK_FALSE(pat.is_purple());
    CHECK(pat->player.attack_time == 0u);
    CHECK(pat->temple_x == 512);
    CHECK(has(god.say("purple 0"), "No such character."));
}

TEST_CASE("#looting and #mayhem: switch a global flag and say which way")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    CHECK(has(god.say("looting"), "Set looting to on."));
    CHECK((globals()->flags & GF_LOOTING) != 0);
    CHECK(has(god.say("looting"), "Set looting to off."));
    CHECK(has(god.say("mayhem"), "Set mayhem to on."));
    CHECK((globals()->flags & GF_MAYHEM) != 0);
}

TEST_CASE("#cap: sets the player cap, and zero removes it")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    CHECK(has(god.say("cap 40"), "Enabled cap"));
    CHECK((globals()->flags & GF_CAP) != 0);
    CHECK(globals()->cap == 40);
    CHECK(has(god.say("cap 0"), "Removed cap, old setting was at"));
    CHECK((globals()->flags & GF_CAP) == 0);
}

TEST_CASE("#create: a god makes a take-able item from a template into the backpack")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    define_item_template(GEM, {.name = "gem", .flags = IF_TAKE});
    define_item_template(GEM + 1, {.name = "rock"});
    ItemTemplate(GEM + 1)->flags &= ~IF_TAKE;
    CHECK(has(god.say("create 0"), "No such item."));
    CHECK(has(god.say("create 99999"), "Bad item number: 99999."));
    CHECK(has(god.say("create " + std::to_string(GEM + 1)), "item is not take-able."));
    CHECK(has(god.say("create " + std::to_string(GEM)), "created one gem."));
    const unsigned first = god.c->item[0];

    CHECK(Item(first)->temp == GEM);
    for (int k = 0; k < MAXINV; k++) {
        god.c->item[k] = first;
    }
    CHECK(has(god.say("create " + std::to_string(GEM)), "Your inventory is full!"));
    int gems = 0;

    for (Item it : Item::all()) {
        gems += it->temp == GEM;
    }
    CHECK(gems == 1); /* the one there was no room for is gone */
}

TEST_CASE("#erase and #perase: monsters die by #erase, players go by #perase, each refuses the other kind")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 3});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 5});

    CHECK(has(god.say("erase " + num(pat)), "is a player or QM; use #PERASE if you insist."));
    CHECK(has(god.say("perase " + num(rat)), "is not a player; use #ERASE for NPCs."));
    CHECK(has(god.say("erase " + num(rat)), "NPC " + num(rat) + " (Rat) is no more."));
    CHECK(has(god.say("perase " + num(pat)), "Player " + num(pat) + " (Pat) is no more."));
    CHECK(pat->used == USE_EMPTY);
    CHECK(has(god.say("erase " + num(pat)), "is unused anyway."));
}

TEST_CASE("#perase: with the player all they had is gone, and their place on the map is free")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 5});
    const Item things[] = {carry_item(pat, Carried::pack, 0), carry_item(pat, Carried::hand),
                           carry_item(pat, Carried::worn, WN_HEAD), carry_item(pat, Carried::pack, 1)};

    pat->item[1] = 0; /* the last one is in the depot */
    pat->depot[0] = (unsigned)things[3].nr();
    god.say("perase " + num(pat));
    for (const Item it : things) {
        CHECK(it->used == USE_EMPTY);
    }
    CHECK(Tile::at(ARENA_X + 5, ARENA_Y)->ch == 0);
    CHECK(broken_rules().empty());

    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 5});
    rat->flags |= CF_USURP; /* somebody plays it */
    god.say("perase " + num(rat));
    CHECK(rat->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X + 5, ARENA_Y)->ch == 0);
}

TEST_CASE("#ggold: gives gold, or gold and silver, to a character and tells them")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Speaker pat({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);

    CHECK(has(god.say("ggold " + num(pat.c) + " 5"), "Added 0G 5S to Pat."));
    CHECK(pat.c->gold == 5);
    CHECK(has(all_told(pat.ear), "You have been rewarded by the gods. You received 0G 5S."));
    CHECK(has(god.say("ggold " + num(pat.c) + " 5 30"), "Added 5G 30S to Pat."));
    CHECK(pat.c->gold == 5 + 530);
    CHECK(has(god.say("ggold " + num(pat.c) + " 5 99999999999"), "Added"));
}

TEST_CASE("#password: a god sets or removes another player's password")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    CHECK(has(god.say("password " + num(pat) + " swordfish"), "Set Pat's password."));
    CHECK(password_fits("swordfish", pat->passwd_hash));
    CHECK(pat.has(CF_PASSWD));
    CHECK(has(god.say("password " + num(pat)), "Removed Pat's password."));
    CHECK_FALSE(pat.has(CF_PASSWD));
}

TEST_CASE("#lower: takes experience from a character, the way #raise adds it")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Speaker pat({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);

    pat.c->points = 500;
    pat.c->points_tot = 500;
    CHECK(has(god.say("lower " + num(pat.c) + " 120"), "Lowered Pat by 120."));
    CHECK(pat.c->points == 380);
    CHECK(pat.c->points_tot == 380);
    CHECK(has(all_told(pat.ear), "You have been punished by the gods. You lost 120 experience points."));
}

TEST_CASE("#skill: sets a bare skill value within bounds; unknown skills and values are refused")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    CHECK(has(god.say("skill " + num(pat) + " Sword 50"), "Set Sword of Pat to 50."));
    CHECK(pat->skill[SK_SWORD][ST_BARE] == 50);
    CHECK(has(god.say("skill " + num(pat) + " Sword 200"), "Skill amount 200 out of range."));
    CHECK(pat->skill[SK_SWORD][ST_BARE] == 50);
    CHECK(has(god.say("skill 0 Sword 5"), "No such character."));
    for (const char *unknown : {"Swrod", "-1", "5000"}) {
        INFO(unknown);
        CHECK(has(god.say("skill " + num(pat) + " " + unknown + " 60"), "No such skill."));
    }
    for (int n = 0; n < MAXSKILL; n++) {
        CHECK(pat->skill[n][ST_BARE] == (n == SK_SWORD ? 50 : 0));
    }
}

TEST_CASE("#send: moves a character to another character, or to coordinates")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    const int x = ARENA_X + 20;

    god.say("send " + num(pat) + " " + std::to_string(x) + " " + std::to_string(ARENA_Y));
    CHECK(pat->x == x);
    CHECK(pat->y == ARENA_Y);
    CHECK(has(god.say("send " + num(pat) + " 5000 5000"), "Bad coordinates(5000 5000)"));

    Character bob = make_player({.name = "Bob", .x = ARENA_X, .y = ARENA_Y + 20});

    god.say("send " + num(pat) + " " + num(bob));
    CHECK(abs(pat->x - bob->x) <= 1);
    CHECK(abs(pat->y - bob->y) <= 1);
    CHECK(god.c->x == ARENA_X);
}

TEST_CASE("#send and #summon: whoever is not in the game is not put on the map")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    const std::string there = " " + std::to_string(ARENA_X + 20) + " " + std::to_string(ARENA_Y);

    pat.as_played().log_out(0, LO_IDLE);
    REQUIRE(pat->used == USE_NONACTIVE);
    CHECK(has(god.say("send " + num(pat) + there), "is not in the game."));
    CHECK(has(god.say("send 500" + there), "Character 500 is not in the game."));
    CHECK(has(god.say("send 0" + there), "No such character."));
    CHECK(has(god.say("summon " + num(pat)), "No such character."));
    CHECK(broken_tiles().empty());
}

TEST_CASE("#soulstone: makes a soulstone holding experience, with its rank, into the backpack")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    define_item_template(IT_SOULSTONE, {.name = "soulstone"});
    god.say("soulstone 1000");
    const Item it(god.c->item[0]);

    REQUIRE(it);
    CHECK(std::string(it->name) == "Soulstone");
    CHECK(std::string(it->description)
                  .find("Level " + std::to_string(Ranks::rank_of(1000)) + " soulstone, holding 1000 exp.") == 0u);
    CHECK(it->driver == IDR_SOULSTONE);
    CHECK(it->temp == 0); /* no longer the template's: it is not made anew */
    CHECK(SoulstoneData(it).exp() == 1000);
    CHECK(SoulstoneData(it).rank() == (unsigned)Ranks::rank_of(1000));
}

TEST_CASE("#summon: brings a character, or the n-th of a name and rank, in front of the god")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 20});

    CHECK(has(god.say("summon"), "summon whom?"));
    CHECK(has(god.say("summon 0"), "No such character."));
    CHECK(has(god.say("summon " + num(god.c)), "You can't summon yourself!"));
    CHECK(has(god.say("summon " + num(pat)), "Pat was summoned."));
    CHECK(abs(pat->x - god.c->x) <= 2);
    CHECK(has(god.say("summon Zzzz Mercenary"), "Couldn't find a Zzzz Mercenary."));
    CHECK(has(god.say("summon Pat 99"), "No such rank: 99"));
}

TEST_CASE("#tavern: a usurping god is refused: not with NPCs")
{
    BlankWorld w;
    Speaker u({.name = "Zeus", .flags = CF_GOD | CF_USURP});

    CHECK(has(u.say("tavern"), "Not with NPCs!"));
}

TEST_CASE("#tinfo and #iinfo: where an item is, by template or number, and the refusals")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    define_item_template(GEM, {.name = "gem", .flags = IF_TAKE});
    CHECK(has(god.say("tinfo 0"), "There's no such item."));
    CHECK(has(god.say("tinfo " + std::to_string(GEM)), "No gem is in the game."));
    Item it = carry_item(god.c, Carried::pack, 0, {.name = "gem"});

    it->temp = GEM;
    const std::string text = god.say("tinfo " + std::to_string(GEM));

    CHECK(has(text, "Owner: Zeus (" + num(god.c) + ")"));
    CHECK(has(god.say("iinfo " + std::to_string(it.nr())), "Owner: Zeus (" + num(god.c) + ")"));
    CHECK(has(god.say("iinfo 0"), "Argument out of bounds."));
    CHECK(has(god.say("iinfo " + std::to_string(MAXITEM - 2)), "There's no such item."));
}

TEST_CASE("#save: writes a player's login file into the export directory")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 5});

    CHECK(has(god.say("save " + num(rat)), "is not a player."));
    CHECK(has(god.say("save " + num(pat)), "Saved as .save/Pat.moa."));
    CHECK(access(".save/Pat.moa", R_OK) == 0);
}

TEST_CASE("#grolmstart: with no Grolmy about he is dead")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    CHECK(has(god.say("grolmstart"), "Grolmy is dead."));
}
