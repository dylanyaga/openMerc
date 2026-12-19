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

#include "characterize.h"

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

TEST_CASE("# commands: a character number past the characters names nobody")
{
    /* dbatoi() and char_from_arg() turned any digits into a character
       number: "#allow 99999" (any player) read the name of a character far
       past the array, "#give 99999" (staff) put the held item there */
    OpenWorld w;
    const int litan = 1344;
    Listener ear(MAXPLAYER - 1); /* connected: what he is told gets formatted */
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    char line[64];
    for (const char *nr : {"8192", "99999", "2147483647"}) {
        world.chars[litan].player.allowed_looter = 5;
        world.chars[litan].player.say_count = 0;
        snprintf(line, sizeof(line), "allow %s", nr);
        capture_stderr([&] { Character(litan).command(line); });
        Digest told;
        ear.fold(told);
        CHECK(v(world.chars[litan].player.allowed_looter) == 0); /* nobody, as for an unknown name */
    }
    CHECK(dbatoi("8191") == 8191);
    CHECK(dbatoi("8192") == 0);
    CHECK(dbatoi("0") == 0);
    CHECK(Character(litan).char_from_arg("99999") == 0);
    CHECK(Character(litan).char_from_arg("1") == 1);

    /* #give: only to a character that exists ("#give 0" put it into the
       empty record 0) */
    world.chars[litan].flags |= CF_GOD;
    int empty = 0;
    for (int cn = MAXCHARS - 1; cn > 0 && !empty; cn--) {
        if (world.chars[cn].used == USE_EMPTY) {
            empty = cn;
        }
    }
    REQUIRE(empty);
    snprintf(line, sizeof(line), "give %d", empty);
    game().item_pool.init();
    int potion = Item::create(IT_HEALPOTION).nr();
    REQUIRE(potion);
    const char *gives[] = {"give 0", "give 99999", line};
    for (const char *cmd : gives) {
        world.chars[litan].citem = potion;
        world.chars[litan].player.say_count = 0;
        char text[64];
        snprintf(text, sizeof(text), "%s", cmd);
        capture_stderr([&] { Character(litan).command(text); });
        std::string told = ear.text();
        CHECK(told.find("No such character.") != std::string::npos);
        CHECK(v(world.chars[litan].citem) == v(potion));
    }
    CHECK(v(world.chars[0].used) == USE_EMPTY);
}

TEST_CASE("#grolminfo: a state outside the three names says unknown")
{
    /* the range check read "state >= 0 || state <= 2", always true, so any
       other state indexed states[] outside its three names */
    OpenWorld w;
    const int god = 1, grolmy = 100;
    Listener ear(MAXPLAYER - 1);
    ear.attach(god);
    ear.c.state = LoginState::normal;
    world.chars[grolmy].temp = CT_GROLMY;
    world.chars[grolmy].used = USE_ACTIVE;
    world.chars[grolmy].flags &= ~CF_BODY;
    for (int cn = 1; cn < grolmy; cn++) { /* the info goes to the first one */
        if (world.chars[cn].temp == CT_GROLMY) {
            world.chars[cn].temp = 0;
        }
    }
    world.chars[grolmy].npc_state.stunrun.state = 1;
    god_grolm_info(Character(god));
    CHECK(ear.text().find("state=moving_out") != std::string::npos);
    for (int state : {3, 5, -1, 100000}) {
        world.chars[grolmy].npc_state.stunrun.state = state;
        god_grolm_info(Character(god));
        CHECK(ear.text().find("state=unknown") != std::string::npos);
    }
}

TEST_CASE("#mirror: the mirror gets the boosted skill and the god's values, the player keeps his")
{
    /* the hand to hand skill and weapon/armour values were written to the
       target player instead of the mirror, and with a bonus argument the
       target checks were skipped */
    OpenWorld w;
    srandom(7);
    game().item_pool.init();
    game().pathfinder.init();
    ensure_see_map();
    const int god = 1, litan = 1344;
    world.chars[god].flags |= CF_GOD;
    stand(god, 400, 400);
    stand(litan, 404, 400);
    struct character &t = world.chars[litan];
    t.kindred = KIN_MERCENARY;
    t.skill[SK_SWORD][0] = 80;
    t.skill[SK_HAND][0] = 10;
    world.chars[god].weapon = 37;
    world.chars[god].armor = 45;
    struct character before = world.chars[litan];

    auto empty_slots = [] {
        std::vector<int> v;
        for (int cn = 1; cn < MAXCHARS; cn++) {
            if (world.chars[cn].used == USE_EMPTY) {
                v.push_back(cn);
            }
        }
        return v;
    };
    std::vector<int> free_before = empty_slots();

    char who[] = "Litan", bonus[] = "20";
    capture_stderr([&] { god_mirror(Character(god), who, bonus); });

    int mirror = 0;
    for (int cn : free_before) {
        if (world.chars[cn].used != USE_EMPTY) {
            mirror = cn;
        }
    }
    REQUIRE(mirror);
    const struct character &m = world.chars[mirror];
    CHECK(std::string(m.name) == "Litan");
    CHECK(v(m.skill[SK_HAND][0]) == 100); /* sword 80 + bonus 20 */
    CHECK(v(m.weapon_bonus) == 37);
    CHECK(v(m.armor_bonus) == 45);
    CHECK(v(t.skill[SK_HAND][0]) == 10);
    CHECK(v(t.weapon) == v(before.weapon));
    CHECK(v(t.armor) == v(before.armor));

    /* a big bonus stops at 250 instead of wrapping */
    char big[] = "500";
    capture_stderr([&] { god_mirror(Character(god), who, big); });
    int mirror2 = 0;
    for (int cn : free_before) {
        if (cn != mirror && world.chars[cn].used != USE_EMPTY) {
            mirror2 = cn;
        }
    }
    REQUIRE(mirror2);
    CHECK(v(world.chars[mirror2].skill[SK_HAND][0]) == 250);

    /* an unknown name or an NPC makes no mirror, with or without a bonus */
    int npc = first_npc();
    REQUIRE(npc);
    struct character zero = world.chars[0];
    size_t free_now = empty_slots().size();
    char nobody[] = "Nobodyhere", five[] = "5", none[] = "";
    char npcnr[16];
    snprintf(npcnr, sizeof(npcnr), "%d", npc);
    for (char *target : {nobody, npcnr}) {
        for (char *b : {five, none}) {
            capture_stderr([&] { god_mirror(Character(god), target, b); });
        }
    }
    CHECK(empty_slots().size() == free_now);
    CHECK(memcmp(&zero, &world.chars[0], sizeof(zero)) == 0);
}

TEST_CASE("#ignore: all ten names of each list are ignored")
{
    /* ignored_by() checked slots 30-38 and 50-58, so the tenth name of
       either list was listed but not ignored */
    OpenWorld w;
    const int dorun = 1, litan = 1344;
    for (int first : {(int)CHD_IGNORE1ST, (int)CHD_HARDIGNORE1ST}) {
        for (int k = 0; k < 10; k++) {
            for (int n = 0; n < IGNORED; n++) {
                world.chars[litan].player.ignored[n] = 0;
                world.chars[litan].player.hard_ignored[n] = 0;
            }
            (first == CHD_IGNORE1ST ? world.chars[litan].player.ignored : world.chars[litan].player.hard_ignored)[k] =
                    dorun;
            int slot = first + k;
            INFO(slot);
            CHECK(Character(dorun).ignored_by(Character(litan), 0));
            CHECK(Character(dorun).ignored_by(Character(litan), 1) == (first == CHD_HARDIGNORE1ST));
        }
    }
}

TEST_CASE("#closenemey: says what it set")
{
    /* god_set_gflag had no name for GF_CLOSEENEMY: "Set unknown to on." */
    OpenWorld w;
    const int god = 1;
    Listener ear(MAXPLAYER - 1);
    ear.attach(god);
    ear.c.state = LoginState::normal;
    globals()->flags &= ~GF_CLOSEENEMY;
    god_set_gflag(Character(god), GF_CLOSEENEMY);
    CHECK(ear.text().find("Set close enemy to on.") != std::string::npos);
    CHECK((globals()->flags & GF_CLOSEENEMY) != 0);
    god_set_gflag(Character(god), GF_CLOSEENEMY);
    CHECK(ear.text().find("Set close enemy to off.") != std::string::npos);
}

TEST_CASE("#steal and #sort in build mode end their answer with a line break")
{
    /* both answers lacked "\n", so the next message ran on in the same line */
    OpenWorld w;
    game().item_pool.init();
    const int god = 1, litan = 1344;
    Listener ear(MAXPLAYER - 1);
    ear.attach(god);
    ear.c.state = LoginState::normal;
    auto said = [&] {
        std::string t = ear.text(), o;
        for (char ch : t) {
            if (ch) {
                o += ch;
            }
        }
        return o;
    };

    for (int n = 0; n < MAXINV; n++) {
        world.chars[god].item[n] = 0;
        world.chars[litan].item[n] = 0;
    }
    int potion = Item::create(IT_HEALPOTION).nr();
    REQUIRE(potion);
    REQUIRE(Character(litan).take(Item(potion)));
    said();
    char nr[16];
    snprintf(nr, sizeof(nr), "%d", potion);
    god_steal(Character(god), "1344", nr);
    std::string t = said();
    CHECK(t.find("You stole") == 0);
    CHECK(t.back() == '\n');

    world.chars[god].flags |= CF_BUILDMODE;
    Character(god).sort_inventory("");
    t = said();
    CHECK(t == "Not in build-mode, dude.\n");
}

TEST_CASE("#lower: a negative amount changes nothing")
{
    /* it warned "Lowering by a negative amount??" and then raised the
       character by that much */
    OpenWorld w;
    const int god = 1, litan = 1344;
    struct character before = world.chars[litan];
    capture_stderr([&] { exp_lower.apply(Character(god), Character(litan), -50); });
    CHECK(memcmp(&before, &world.chars[litan], sizeof(before)) == 0);
    capture_stderr([&] { exp_lower.apply(Character(god), Character(litan), 50); });
    CHECK(v(world.chars[litan].points_tot) == v(before.points_tot) - 50);
    CHECK(v(world.chars[litan].points) == v(before.points) - 50);
}

TEST_CASE("#lookdepot: lists the first and the last depot slot")
{
    OpenWorld w;
    game().item_pool.init();
    const int god = 1, litan = 1344;
    struct character &p = world.chars[litan];
    for (int n = 0; n < MAXDEPOT; n++) {
        p.depot[n] = 0;
    }
    int first = Item::create(IT_HEALPOTION).nr(), last = Item::create(IT_HEALPOTION).nr();
    REQUIRE(first);
    REQUIRE(last);
    p.depot[0] = first;
    p.depot[MAXDEPOT - 1] = last;
    Listener ear(MAXPLAYER - 1);
    ear.attach(god);
    ear.c.state = LoginState::normal;
    depot_look.show(Character(god), "1344");
    std::string t;
    for (char ch : ear.text()) {
        if (ch) {
            t += ch;
        }
    }
    char want[64];
    snprintf(want, sizeof(want), "%6d: %s\n", first, world.items[first].name);
    CHECK(t.find(want) != std::string::npos);
    snprintf(want, sizeof(want), "%6d: %s\n", last, world.items[last].name);
    CHECK(t.find(want) != std::string::npos);
    CHECK(t.find("Total : 2 items.\n") != std::string::npos);
}

TEST_CASE("#noshout, #nostaff, #notell: each toggles its own flag and logs its own name")
{
    OpenWorld w;
    const int litan = 1344;
    std::string logged;
    {
        LogTo log("toggles.log");
        world.chars[litan].flags |= CF_IMP; /* #nostaff is for gods and imps */
        for (const char *cmd : {"noshout", "nostaff", "notell", "notell"}) {
            char line[16];
            snprintf(line, sizeof(line), "%s", cmd);
            world.chars[litan].player.say_count = 0;
            capture_stderr([&] { Character(litan).command(line); });
        }
        logged = read_file(log.file);
    }
    unsigned long long flags = world.chars[litan].flags;
    bool noshout = flags & CF_NOSHOUT, nostaff = flags & CF_NOSTAFF, notell = flags & CF_NOTELL;
    CHECK(noshout);
    CHECK(nostaff);
    CHECK(!notell);
    size_t a = logged.find("Set noshout to on"), b = logged.find("Set nostaff to on"),
           c = logged.find("Set notell to on"), e = logged.find("Set notell to off");
    CHECK(a != std::string::npos);
    CHECK(b != std::string::npos);
    CHECK(c != std::string::npos);
    CHECK(e != std::string::npos);
    CHECK(a < b);
    CHECK(b < c);
    CHECK(c < e);
}

TEST_CASE("#iignore: no talk or emotes from that player nearby; #ignore keeps them")
{
    /* #iignore always claimed to block normal talk too, but its list was
       checked only for #tell and #shout, like #ignore's */
    OpenWorld w;
    game().pathfinder.init();
    ensure_see_map();
    const int dorun = 1, litan = 1344;
    stand(dorun, 400, 400);
    stand(litan, 402, 400);
    world.chars[dorun].flags &= ~(CF_GOD | CF_INVISIBLE);
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    auto heard = [&] {
        std::string t = ear.text(), o;
        for (char ch : t) {
            if (ch) {
                o += ch;
            }
        }
        return o;
    };
    auto talk = [&] {
        heard();
        game().map.area_say(Character(dorun), world.chars[dorun].x, world.chars[dorun].y, "hello");
        char emote[] = "emote waves";
        world.chars[dorun].player.say_count = 0;
        capture_stderr([&] { Character(dorun).command(emote); });
        return heard();
    };
    for (int n = 0; n < IGNORED; n++) {
        world.chars[litan].player.ignored[n] = 0;
        world.chars[litan].player.hard_ignored[n] = 0;
    }

    std::string t = talk();
    CHECK(t.find("hello") != std::string::npos);
    CHECK(t.find("waves.") != std::string::npos);

    world.chars[litan].player.ignored[3] = dorun; /* #ignore: talk still heard */
    t = talk();
    CHECK(t.find("hello") != std::string::npos);
    CHECK(t.find("waves.") != std::string::npos);

    world.chars[litan].player.ignored[3] = 0;
    world.chars[litan].player.hard_ignored[HARD_IGNORED - 1] = dorun; /* #iignore: neither */
    t = talk();
    CHECK(t.find("hello") == std::string::npos);
    CHECK(t.find("waves.") == std::string::npos);

    world.chars[dorun].flags |= CF_GOD; /* gods get through */
    t = talk();
    CHECK(t.find("hello") != std::string::npos);
    CHECK(t.find("waves.") != std::string::npos);
}

TEST_CASE("#enemy: a dead NPC has no enemy list")
{
    OpenWorld w;
    const int god = 1;
    Listener ear(MAXPLAYER - 1);
    ear.attach(god);
    ear.c.state = LoginState::normal;
    int npc = 0;
    for (Character c : Character::all()) {
        if (!c.is_player() && !c.is_body() && c->used == USE_ACTIVE) {
            npc = c.nr();
            break;
        }
    }
    REQUIRE(npc);
    char nr[16], none[1] = "";
    snprintf(nr, sizeof(nr), "%d", npc);
    world.chars[npc].flags |= CF_BODY;
    do_enemy(Character(god), nr, none);
    std::string t;
    for (char ch : ear.text()) {
        if (ch) {
            t += ch;
        }
    }
    CHECK(t.find("#ENEMY only works on NPCs; ") != std::string::npos);
    CHECK(t.find(" is dead.") != std::string::npos);
}
