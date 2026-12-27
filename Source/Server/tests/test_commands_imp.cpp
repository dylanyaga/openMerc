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
 * The imps' # commands (game/commands/imp.cpp and the god_* steps they call),
 * said by an imp on a blank world: who may say them, what the imp is told
 * and what changes in the records.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/commands/chat_command.h"

#include "fixture.h"
#include "command_speaker.h"

TEST_CASE("imp commands: a plain player and a staff member do not know them")
{
    BlankWorld w;
    Speaker p({.name = "Pat"});
    Speaker st({.name = "Sam", .flags = CF_STAFF, .x = ARENA_X + 3}, MAXPLAYER - 2);

    for (const char *line : {"luck 1 5", "slap 1", "itell hi", "kick 1", "listimps", "enter", "usurp 5", "write hi"}) {
        INFO(line);
        CHECK(has(p.say(line), "Unknown command #"));
        CHECK(has(st.say(line), "Unknown command #"));
    }
}

TEST_CASE("#luck and #noluck: set a player's luck to a value or its negative; a monster has none")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 5});

    CHECK(has(imp.say("luck " + num(pat) + " 7"), "Set Pat luck to 7."));
    CHECK(pat->luck == 7);
    CHECK(has(imp.say("noluck " + num(pat) + " 4"), "Set Pat luck to -4."));
    CHECK(pat->luck == -4);
    CHECK(has(imp.say("luck " + num(rat) + " 7"), "is not a player."));
    CHECK(rat->luck == 0);
    CHECK(has(imp.say("luck 0 7"), "No such character."));
    CHECK(has(imp.say("luck 99999 7"), "No such character."));
}

TEST_CASE("#slap: takes five points off each of a character's pools above ten and tells everyone near")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Speaker pat({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);

    pat.c->a_hp = 20000;
    pat.c->a_end = 5000;
    pat.c->a_mana = 20000;
    CHECK(has(imp.say("slap " + num(pat.c)), "Slapped Pat."));
    CHECK(pat.c->a_hp == 15000);
    CHECK(pat.c->a_end == 5000); /* a pool at or below 10000 is spared */
    CHECK(pat.c->a_mana == 15000);
    CHECK(has(all_told(pat.ear), "A god reaches down and slaps you in the face."));
}

TEST_CASE("#slap: nobody, an unused number, a god and a character who is not around are refused")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character zeus = make_player({.name = "Zeus", .flags = CF_GOD, .x = ARENA_X + 3});

    CHECK(has(imp.say("slap 0"), "No such character."));
    CHECK(has(imp.say("slap " + num(zeus)), "is not available to feel your punishment."));
    CHECK(has(imp.say("slap " + std::to_string(MAXCHARS)), "No such character."));
}

TEST_CASE("#sprite: an imp gives a monster another look by its name; a player's only a god may change")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 3});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 5});

    game().sprites = {};
    game().sprites.add(2000, "characters/ratling");
    game().sprites.add(7000, "characters/skeleton");
    game().sprites.add(8000, "characters/templar_m");
    game().sprites.add(300, "items/skeleton_key");
    rat->sprite = 2000;
    pat->sprite = 2000;
    CHECK(has(imp.say("sprite " + num(rat) + " skeleton"), "former sprite was characters/ratling."));
    CHECK(rat->sprite == 7000);
    for (const char *none : {" bone", " skeleton_key", " 5", ""}) {
        INFO(none);
        CHECK(has(imp.say("sprite " + num(rat) + none), "There are: ratling, skeleton, templar_m."));
    }
    CHECK(rat->sprite == 7000);
    CHECK(has(imp.say("sprite " + num(rat) + " templar_m"), "former sprite was characters/skeleton."));
    CHECK(rat->sprite == 8000);
    CHECK(has(imp.say("sprite " + num(pat) + " skeleton"), "Sorry, you cannot change a player's sprite."));
    CHECK(pat->sprite == 2000);
}

TEST_CASE("#name: a god renames anyone, an imp only his own thralls, and the name is three to thirty-five letters")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 3});

    CHECK(has(imp.say("name " + num(rat) + " Fido"), "isn't one of your thralls."));
    rat->npc_state.master = imp.c.nr();
    CHECK(has(imp.say("name " + num(rat) + " Fido"), "Done."));
    CHECK(std::string(rat->name) == "Fido");
    CHECK(std::string(rat->reference) == "Fido");
    CHECK(has(imp.say("name " + num(rat) + " Al"), "Name too short or long."));
    CHECK(has(imp.say("name " + num(rat) + " " + std::string(36, 'x')), "Name too short or long."));
    CHECK(has(imp.say("name " + num(rat)), "Name too short or long."));
    CHECK(std::string(rat->name) == "Fido");
    CHECK(has(imp.say("name " + num(rat) + " Rex"), "Done.")); /* three letters, and thirty-five, are enough */
    CHECK(std::string(rat->name) == "Rex");
    CHECK(has(imp.say("name " + num(rat) + " " + std::string(35, 'x')), "Done."));
    CHECK(std::string(rat->name) == std::string(35, 'x'));

    Character other = make_npc({.name = "Cat", .x = ARENA_X + 5});

    imp.c->flags |= CF_GOD;
    CHECK(has(imp.say("name " + num(other) + " Tom"), "Done.")); /* not his thrall, but he is a god now */
    CHECK(std::string(other->name) == "Tom");
}

TEST_CASE("#nodesc: removes a player's description once, and the next use gives the right back")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Speaker pat({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);

    copy_text(pat.c->description, "rude words");
    const std::string first = imp.say("nodesc " + num(pat.c));

    CHECK(has(first, "Reset description of Pat"));
    CHECK(pat.c.has(CF_NODESC));
    CHECK(std::string(pat.c->description) == "Pat chose an indecent description and it was removed by the gods.");
    CHECK(has(all_told(pat.ear), "A god has removed your inappropriate description."));
    CHECK(has(imp.say("nodesc " + num(pat.c)), "is again able to change his/her description."));
    CHECK_FALSE(pat.c.has(CF_NODESC));
    CHECK(has(all_told(pat.ear), "The gods have restored your ability to describe yourself."));
}

TEST_CASE("#mark: marks a player with a text up to 159 characters, and removes the mark without one")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 5});

    CHECK(has(imp.say("mark " + num(pat) + " watch him"), "Marked Pat with \"watch him\""));
    CHECK(std::string(pat->player.imp_mark) == "watch him");
    imp.say("mark " + num(pat) + " " + std::string(200, 'y'));
    CHECK(strlen(pat->player.imp_mark) == 159u);
    CHECK(has(imp.say("mark " + num(pat)), "Removed mark"));
    CHECK(std::string(pat->player.imp_mark) == "");
    CHECK(has(imp.say("mark " + num(rat) + " x"), "That's not a player"));
}

TEST_CASE("#invisible, #infrared, #nowho, #nolist, #ccp: each toggles its flag and says which way")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP | CF_USURP});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    CHECK(has(imp.say("invisible " + num(pat)), "Set invisible on Pat to on."));
    CHECK(pat.has(CF_INVISIBLE));
    CHECK(has(imp.say("invisible " + num(pat)), "Set invisible on Pat to off."));
    CHECK_FALSE(pat.has(CF_INVISIBLE));
    CHECK(has(imp.say("infrared " + num(pat)), "Set infrared on Pat to on."));
    CHECK(pat.has(CF_INFRARED));
    CHECK(has(imp.say("nowho " + num(pat)), "Set nowho on Pat to on."));
    CHECK(pat.has(CF_NOWHO));
    CHECK(has(imp.say("nolist " + num(pat)), "Set nolist on Pat to on."));
    CHECK(pat.has(CF_NOLIST));
    CHECK(has(imp.say("ccp " + num(pat)), "Set ccp on Pat to on."));
    CHECK(pat.has(CF_CCP));
    CHECK(has(imp.say("invisible 99999"), "does not exist"));
}

TEST_CASE("#immortal: only an imp's usurped body toggles its own flag")
{
    BlankWorld w;
    Speaker u({.name = "Ivy", .flags = CF_USURP});

    CHECK(has(u.say("immortal"), "Set immortal on Ivy to on."));
    CHECK(u.c.has(CF_IMMORTAL));
    CHECK(has(u.say("immortal"), "Set immortal on Ivy to off."));
}

TEST_CASE("#enter and #leave: an imp is announced coming and going and is hidden or shown in the list")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP | CF_NOWHO | CF_INVISIBLE});
    Speaker pat({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);

    imp.say("enter");
    CHECK_FALSE(imp.c.has(CF_NOWHO));
    CHECK_FALSE(imp.c.has(CF_INVISIBLE));
    CHECK(has(all_told(pat.ear), "Ivy entered the game."));
    imp.say("leave");
    CHECK(imp.c.has(CF_NOWHO));
    CHECK(imp.c.has(CF_INVISIBLE));
    CHECK(has(all_told(pat.ear), "Ivy left the game."));
}

TEST_CASE("#itell: imps and usurpers hear it; a usurper is named with his imp; a quiet imp croaks")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Speaker other({.name = "Ola", .flags = CF_IMP, .x = ARENA_X + 3}, MAXPLAYER - 2);
    Speaker staff({.name = "Sam", .flags = CF_STAFF, .x = ARENA_X + 5}, MAXPLAYER - 3);

    CHECK(has(imp.say("itell"), "Imp-Tell. Yes. imp-tell it will be."));
    imp.say("itell hello");
    CHECK(has(all_told(other.ear), "Ivy imp-tells: \"hello\""));
    CHECK(all_told(staff.ear).empty());
    Speaker body({.name = "Puppet", .flags = CF_USURP, .x = ARENA_X + 7}, MAXPLAYER - 4);

    body.c->any.usurped_by = imp.c.nr();
    body.say("itell boo");
    CHECK(has(all_told(other.ear), "Puppet (Ivy) imp-tells: \"boo\""));
    imp.say("itell again");
    CHECK(has(all_told(body.ear), "Ivy imp-tells: \"again\""));
    imp.c->flags |= CF_SHUTUP;
    CHECK(has(imp.say("itell hush"), "you only produce a croaking sound."));
}

TEST_CASE("#nostaff: an imp turns staff talk off and on")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});

    CHECK(has(imp.say("nostaff"), "You will no longer hear people using #stell."));
    CHECK(imp.c.has(CF_NOSTAFF));
    CHECK(has(imp.say("nostaff"), "You will hear people using #stell."));
}

TEST_CASE("#give: the item under the cursor goes to a character, with nothing there nothing is given")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    CHECK(has(imp.say("give " + num(pat)), "You have nothing under your mouse cursor!"));
    Item it = carry_item(imp.c, Carried::hand, 0, {.name = "gem"});
    it->temp = 4711;

    CHECK(has(imp.say("give 0"), "No such character."));
    std::string answer;
    const std::string log = logged([&] { answer = imp.say("give " + num(pat)); });

    CHECK(has(answer, "gem given to Pat."));
    CHECK(has(log, "IMP: Gave gem (t=4711) to Pat")); /* its template, as in every other line of the log */
    CHECK(imp.c.hand().empty());
    bool found = false;

    for (auto [slot, held] : pat.inventory()) {
        found = found || held.nr() == it.nr();
    }
    CHECK(found);
}

TEST_CASE("#write: makes a note with the text in the first free backpack slot, and refuses a full backpack")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});

    define_item_template(IT_PARCHMENT, {.name = "parchment"});
    imp.say("write remember the milk");
    const unsigned in = imp.c->item[0];

    REQUIRE(in != 0u);
    CHECK(std::string(Item(in)->description) == "remember the milk");
    CHECK((Item(in)->flags & IF_NOEXPIRE) != 0u);
    CHECK(Item(in)->temp == 0); /* made from no template any more: it is no parchment for a recipe */
    CHECK(holds_well(imp.c));
    imp.say("write " + std::string(199, 'z'));
    CHECK(imp.c->item[1] == 0u); /* too long: no note */
    for (int k = 1; k < MAXINV; k++) {
        imp.c->item[k] = in;
    }
    CHECK(has(imp.say("write one more"), "You failed to create a note. Inventory is full!"));
}

TEST_CASE("#npclist: names the monsters and templates containing a text of three to thirty-five letters")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Giant Rat", .x = ARENA_X + 3});

    define_char_template(FIXTURE_CHAR_TEMPLATE - 1, {.name = "Giant Rat template"});
    CHECK(has(imp.say("npclist"), "Gimme a name to work with, dude!"));
    CHECK(has(imp.say("npclist ab"), "What kind of name is that, dude?"));
    const std::string text = imp.say("npclist Rat");

    CHECK(has(text, "C" + std::string(4 - num(rat).size(), ' ') + num(rat) + " Giant Rat"));
    CHECK(has(text, "Giant Rat template   a kind"));
    CHECK(has(text, "1 characters, "));
    CHECK(has(text, " templates by that name"));
    CHECK(has(imp.say("npclist Zzzz"), "0 characters, 0 templates by that name"));
    CHECK(has(imp.say("npclist " + std::string(35, 'z')), "0 characters, 0 templates by that name"));
    CHECK(has(imp.say("npclist " + std::string(36, 'z')), "What kind of name is that, dude?"));
}

TEST_CASE("#respawn: sets the template to respawn, within the template numbers")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});

    CHECK(has(imp.say("respawn 0"), "That template number is a bit strange"));
    CHECK(has(imp.say("respawn 99999"), "That template number is a bit strange"));
    CHECK(has(imp.say("respawn " + std::to_string(MAXTCHARS)), "That template number is a bit strange"));
    CHECK(globals()->reset_char == 0);
    imp.say("respawn 12");
    CHECK(globals()->reset_char == 12);
    imp.say("respawn 1");
    CHECK(globals()->reset_char == 1);
}

TEST_CASE("#raise: adds experience to a character and checks for a new level; a negative amount is refused")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Speaker pat({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);

    pat.c->points = 10;
    pat.c->points_tot = 10;
    CHECK(has(imp.say("raise " + num(pat.c) + " 100"), "Raised Pat by 100."));
    CHECK(pat.c->points == 110);
    CHECK(pat.c->points_tot == 110);
    CHECK(has(all_told(pat.ear), "You have been rewarded by the gods. You received 100 experience points."));
    /* a minus sign is not read as part of a word, so "-5" arrives as an empty word: zero */
    CHECK(has(imp.say("raise " + num(pat.c) + " -5"), "Raised Pat by 0."));
    CHECK(pat.c->points == 110);
}

TEST_CASE("#goto: an imp moves to a character, to coordinates or by some steps in a direction")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 9});

    imp.say("goto " + num(pat));
    CHECK(abs(imp.c->x - pat->x) <= 1);
    CHECK(abs(imp.c->y - pat->y) <= 1);
    const int x0 = ARENA_X + 20;

    imp.say("goto " + std::to_string(x0) + " " + std::to_string(ARENA_Y));
    CHECK(imp.c->x == x0);
    imp.say("goto s 3");
    CHECK(imp.c->x == x0 + 3);
    imp.say("goto n 1");
    CHECK(imp.c->x == x0 + 2);
    CHECK(imp.c->y == ARENA_Y);
    imp.say("goto e 4"); /* (north and south are x, east and west y) */
    CHECK(imp.c->y == ARENA_Y + 4);
    imp.say("goto w 6");
    CHECK(imp.c->y == ARENA_Y - 2);
    CHECK(imp.c->x == x0 + 2);
    CHECK(has(imp.say("goto 5000 5000"), "Bad coordinates(5000 5000)"));
    CHECK(has(imp.say("goto 99999"), "Bad character: 99999!"));
}

TEST_CASE("#goto: a character who is a god cannot be gone to by an imp")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character zeus = make_player({.name = "Zeus", .flags = CF_GOD, .x = ARENA_X + 9});

    CHECK(has(imp.say("goto " + num(zeus)), "Bad character: "));
    CHECK(imp.c->x == ARENA_X);
}

TEST_CASE("#kick: a monster is not a player, and nobody is no character")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 3});

    CHECK(has(imp.say("kick " + num(rat)), "is not a player!"));
    CHECK(has(imp.say("kick 0"), "No such character."));
}

TEST_CASE("#ipshow: lists the addresses a player logged in from, four numbers each")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    pat->player.login_nets[0] = 1 | (2 << 8) | (3 << 16) | (4 << 24);
    const std::string text = imp.say("ipshow " + num(pat));

    CHECK(has(text, "Pat is know to log on from the following addresses:"));
    CHECK(has(text, "1.2.3.4"));
    CHECK(has(text, "0.0.0.0"));
}

TEST_CASE("#listblack, #listgolden and #listimps: list the flagged players")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character bad = make_player({.name = "Bad", .flags = CF_BLACK, .x = ARENA_X + 3});
    Character good = make_player({.name = "Good", .flags = CF_GOLDEN, .x = ARENA_X + 5});

    const std::string black = imp.say("listblack");

    CHECK(has(black, num(bad) + " Bad"));
    CHECK_FALSE(has(black, "Good"));
    const std::string golden = imp.say("listgolden");

    CHECK(has(golden, num(good) + " Good"));
    CHECK_FALSE(has(golden, " Bad"));
    const std::string imps = imp.say("listimps");

    CHECK(has(imps, "Ivy"));
    CHECK(has(imps, "1 imp."));
}
