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
 * God commands (game/god/) and other small rules of the game.
 */
#include "testutil.h"

#include "core/server.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "app/game.h"
#include "core/helper.h"
#include "game/items/items.h"
#include "game/god/god.h"
#include "game/characters/do.h"

#include "command_speaker.h"

TEST_CASE("#create: a number past the item templates is refused")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    define_item_template(IT_HEALPOTION, {.name = "potion"});
    for (int nr : {MAXTITEM, MAXTITEM + 1, MAXITEM - 1}) {
        god_create(god.c, nr);
        CHECK(god.c->item[0] == 0u);
    }
    god_create(god.c, IT_HEALPOTION);
    CHECK(god.c->item[0] != 0u);
}

TEST_CASE("#shutup: a number past the characters changes nothing and reads no record")
{
    BlankWorld w;
    Speaker ann({.name = "Ann"});
    Character bob = make_player({.name = "Bob", .x = ARENA_X + 1});

    for (int nr : {MAXCHARS, MAXCHARS + 1000, -5}) {
        god_shutup(ann.c, Character(nr));
    }
    CHECK_FALSE(ann.c.has(CF_SHUTUP));
    CHECK_FALSE(bob.has(CF_SHUTUP));
    god_shutup(ann.c, bob);
    CHECK(bob.has(CF_SHUTUP));
}

TEST_CASE("special items: a long template name is cut to fit, the description keeps it whole")
{
    BlankWorld w;

    srandom(5);
    /* "Shining " + 37 characters + " of the Weasel" is 59: more than a name holds */
    define_item_template(IT_TITANIUM_HELMET, {.name = "Exceedingly Long Titanium Helmet Name"});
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

TEST_CASE("# commands: a character number past the characters names nobody")
{
    /* dbatoi() and char_from_arg() turned any digits into a character
       number: "#allow 99999" (any player) read the name of a character far
       past the array, "#give 99999" (staff) put the held item there */
    BlankWorld w;
    Speaker ann({.name = "Ann"});

    for (const char *nr : {"8192", "99999", "2147483647"}) {
        ann.c->player.allowed_looter = 5;
        ann.say(std::string("allow ") + nr);
        CHECK(ann.c->player.allowed_looter == 0); /* nobody, as for an unknown name */
    }
    CHECK(dbatoi("8191") == 8191);
    CHECK(dbatoi("8192") == 0);
    CHECK(dbatoi("0") == 0);
    CHECK(ann.c.char_from_arg("99999") == 0);
    CHECK(ann.c.char_from_arg("1") == 1);

    /* #give: only to a character that exists ("#give 0" put it into the
       empty record 0) */
    ann.c->flags |= CF_GOD;
    Item potion = carry_item(ann.c, Carried::hand);
    for (const char *line : {"give 0", "give 99999", "give 8191"}) {
        INFO(line);
        CHECK(has(ann.say(line), "No such character."));
        CHECK(ann.c.hand().holds(potion));
    }
    CHECK(world.chars[0].used == USE_EMPTY);
}

TEST_CASE("#grolminfo: a state outside the three names says unknown")
{
    /* the range check read "state >= 0 || state <= 2", always true, so any
       other state indexed states[] outside its three names */
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character grolmy = make_npc({.name = "Grolmy", .x = ARENA_X + 1});

    grolmy->temp = CT_GROLMY;
    grolmy->npc_state.stunrun.state = 1;
    god_grolm_info(god.c);
    CHECK(has(all_told(god.ear), "state=moving_out"));
    for (int state : {3, 5, -1, 100000}) {
        grolmy->npc_state.stunrun.state = state;
        god_grolm_info(god.c);
        CHECK(has(all_told(god.ear), "state=unknown"));
    }
}

TEST_CASE("#mirror: the mirror gets the boosted skill and the god's values, the player keeps his")
{
    /* the hand to hand skill and weapon/armour values were written to the
       target player instead of the mirror, and with a bonus argument the
       target checks were skipped */
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character ann = make_player({.name = "Ann", .x = ARENA_X + 4}), rat = make_npc({.name = "Rat", .x = ARENA_X + 8});
    /* the copy just made: the last character */
    const auto mirror = [&](const char *who, const char *bonus) {
        char a[40], b[10];
        Character last;

        snprintf(a, sizeof(a), "%s", who);
        snprintf(b, sizeof(b), "%s", bonus);
        god_mirror(god.c, a, b);
        for (Character c : Character::all()) {
            last = c;
        }
        return last == rat ? Character() : last;
    };

    define_char_template(CT_MIRROR_GHOST, {.name = "Mirror"});
    ann->skill[SK_SWORD][ST_BARE] = 80;
    ann->skill[SK_HAND][ST_BARE] = 10;
    const int weapon = ann->weapon, armor = ann->armor;
    god.c->weapon = 37;
    god.c->armor = 45;

    /* an unknown name or an NPC makes no mirror, with or without a bonus */
    for (const std::string &who : {std::string("Nobodyhere"), num(rat)}) {
        for (const char *bonus : {"5", ""}) {
            CHECK_FALSE(mirror(who.c_str(), bonus));
        }
    }
    CHECK(world.chars[0].used == USE_EMPTY);

    const Character copy = mirror("Ann", "20");
    REQUIRE(copy);
    CHECK(std::string(copy->name) == "Ann");
    CHECK(copy->skill[SK_HAND][ST_BARE] == 100); /* sword 80 + bonus 20 */
    CHECK(copy->weapon_bonus == 37);
    CHECK(copy->armor_bonus == 45);
    CHECK(ann->skill[SK_HAND][ST_BARE] == 10);
    CHECK(ann->weapon == weapon);
    CHECK(ann->armor == armor);

    const Character strong = mirror("Ann", "500"); /* a big bonus stops at 250 instead of wrapping */
    REQUIRE(strong);
    CHECK_FALSE(strong == copy);
    CHECK(strong->skill[SK_HAND][ST_BARE] == 250);
}

TEST_CASE("#ignore: all ten names of each list are ignored")
{
    /* ignored_by() checked slots 30-38 and 50-58, so the tenth name of
       either list was listed but not ignored */
    BlankWorld w;
    Character ann = make_player({.name = "Ann"}), bob = make_player({.name = "Bob", .x = ARENA_X + 1});

    for (const bool hard : {false, true}) {
        auto &list = hard ? ann->player.hard_ignored : ann->player.ignored;

        for (int k = 0; k < IGNORED; k++) {
            INFO("hard ", hard, " name ", k);
            list[k] = bob.nr();
            CHECK(bob.ignored_by(ann, 0));
            CHECK(bob.ignored_by(ann, 1) == hard);
            list[k] = 0;
        }
    }
}

TEST_CASE("#closenemey: says what it set")
{
    /* god_set_gflag had no name for GF_CLOSEENEMY: "Set unknown to on." */
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});

    god_set_gflag(god.c, GF_CLOSEENEMY);
    CHECK(has(all_told(god.ear), "Set close enemy to on."));
    CHECK((globals()->flags & GF_CLOSEENEMY) != 0);
    god_set_gflag(god.c, GF_CLOSEENEMY);
    CHECK(has(all_told(god.ear), "Set close enemy to off."));
}

TEST_CASE("#steal and #sort in build mode end their answer with a line break")
{
    /* both answers lacked "\n", so the next message ran on in the same line */
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character ann = make_player({.name = "Ann", .x = ARENA_X + 1});
    Item potion = carry_item(ann, Carried::pack, 0, {.name = "potion"});

    god_steal(god.c, num(ann).c_str(), std::to_string(potion.nr()).c_str());
    const std::string stole = all_told(god.ear);
    CHECK(stole.rfind("You stole", 0) == 0);
    CHECK(stole.back() == '\n');

    god.c->flags |= CF_BUILDMODE;
    god.c.sort_inventory("");
    CHECK(all_told(god.ear) == "Not in build-mode, dude.\n");
}

TEST_CASE("#lower: a negative amount changes nothing")
{
    /* it warned "Lowering by a negative amount??" and then raised the
       character by that much */
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character ann = make_player({.name = "Ann", .x = ARENA_X + 1});

    ann->points = 200;
    ann->points_tot = 500;
    exp_lower.apply(god.c, ann, -50);
    CHECK(ann->points == 200);
    CHECK(ann->points_tot == 500);
    exp_lower.apply(god.c, ann, 50);
    CHECK(ann->points == 150);
    CHECK(ann->points_tot == 450);
}

TEST_CASE("#lookdepot: lists the first and the last depot slot")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character ann = make_player({.name = "Ann", .x = ARENA_X + 1});
    Item first = make_item({.name = "first", .x = 10, .y = 10}), last = make_item({.name = "last", .x = 11, .y = 10});

    ann->depot[0] = (unsigned)first.nr();
    ann->depot[MAXDEPOT - 1] = (unsigned)last.nr();
    depot_look.show(god.c, num(ann).c_str());
    const std::string said = all_told(god.ear);
    CHECK(has(said, std::to_string(first.nr()) + ": first\n"));
    CHECK(has(said, std::to_string(last.nr()) + ": last\n"));
    CHECK(has(said, "Total : 2 items.\n"));
}

TEST_CASE("#noshout, #nostaff, #notell: each toggles its own flag and logs its own name")
{
    BlankWorld w;
    Speaker ann({.name = "Ann", .flags = CF_IMP}); /* #nostaff is for gods and imps */
    std::string all;

    for (const char *line : {"noshout", "nostaff", "notell", "notell"}) {
        ann.c->player.say_count = 0;
        all += logged([&] { ann.say(line); });
    }
    CHECK(ann.c.has(CF_NOSHOUT));
    CHECK(ann.c.has(CF_NOSTAFF));
    CHECK_FALSE(ann.c.has(CF_NOTELL));
    size_t at = 0;
    for (const char *part : {"Set noshout to on", "Set nostaff to on", "Set notell to on", "Set notell to off"}) {
        INFO(part);
        at = all.find(part, at);
        REQUIRE(at != std::string::npos);
    }
}

TEST_CASE("#iignore: no talk or emotes from that player nearby; #ignore keeps them")
{
    /* #iignore always claimed to block normal talk too, but its list was
       checked only for #tell and #shout, like #ignore's */
    BlankWorld w;
    Speaker ann({.name = "Ann"}), bob({.name = "Bob", .x = ARENA_X + 2}, MAXPLAYER - 2);
    /* whether Ann hears Bob talk and sees him wave: both or neither */
    const auto noticed = [&] {
        all_told(ann.ear);
        game().map.area_say(bob.c, bob.c->x, bob.c->y, "hello");
        bob.c->player.say_count = 0;
        bob.say("emote waves");
        const std::string all = all_told(ann.ear);

        CHECK(has(all, "hello") == has(all, "waves."));
        return has(all, "hello");
    };

    CHECK(noticed());
    ann.c->player.ignored[3] = bob.c.nr(); /* #ignore: talk still heard */
    CHECK(noticed());
    ann.c->player.ignored[3] = 0;
    ann.c->player.hard_ignored[HARD_IGNORED - 1] = bob.c.nr(); /* #iignore: neither */
    CHECK_FALSE(noticed());
    bob.c->flags |= CF_GOD; /* gods get through */
    CHECK(noticed());
}

TEST_CASE("#enemy: a dead NPC has no enemy list")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 1});
    char nr[16], none[1] = "";

    snprintf(nr, sizeof(nr), "%d", rat.nr());
    rat->flags |= CF_BODY;
    do_enemy(god.c, nr, none);
    const std::string said = all_told(god.ear);
    CHECK(has(said, "#ENEMY only works on NPCs; "));
    CHECK(has(said, " is dead."));
}
