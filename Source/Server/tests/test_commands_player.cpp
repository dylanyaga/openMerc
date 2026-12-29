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
 * The # commands everyone has (game/commands/player.cpp): typed as a line,
 * said by a player on a blank world, with what the speaker and the others
 * are told and what changes in the records.
 */
#include "testutil.h"

#include <string.h>

#include <string>

#include "core/server.h"
#include "game/session/passwords.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/commands/chat_command.h"
#include "game/world/calendar.h"

#include "fixture.h"
#include "command_speaker.h"

TEST_CASE("commands: an unknown word is told back in lower case, and a rank the word needs makes it unknown")
{
    BlankWorld w;
    Speaker s;

    CHECK(has(s.say("ZZZZ"), "Unknown command #zzzz"));
    CHECK(has(s.say("god"), "Unknown command #god"));
    CHECK(has(s.say("create"), "Unknown command #create"));
}

TEST_CASE("commands: the first command a typed word abbreviates is the one run")
{
    BlankWorld w;
    Speaker s;

    CHECK(has(s.say("noshou"), "You will no longer hear people #shout."));
    CHECK(has(s.say("nos"), "You will hear people #shout.")); /* #noshout comes before #nostaff... */
}

TEST_CASE("#afk: away with or without a message, and back again")
{
    BlankWorld w;
    Speaker s;

    CHECK(has(s.say("afk"), "Away. Use #afk again to show you're back."));
    CHECK(s.c->player.afk == 1);
    CHECK(has(s.say("afk"), "Back."));
    CHECK(s.c->player.afk == 0);
    const std::string text = s.say("afk at lunch");

    CHECK(has(text, "Away. Use #afk again to show you're back. Message:"));
    CHECK(has(text, "\"at lunch\""));
    CHECK(std::string(s.c->player.afk_text) == "at lunch");
    s.say("afk");
    s.say("afk");
    CHECK(std::string(s.c->player.afk_text) == "");
    s.say("afk");
    /* the message is cut to 48 characters */
    s.say("afk " + std::string(60, 'x'));
    CHECK(strlen(s.c->player.afk_text) == 48u);
}

TEST_CASE("#allow: one player at a time may loot the grave; none again with no name")
{
    BlankWorld w;
    Speaker s({.name = "Ann"});
    Character other = make_player({.name = "Bob", .x = ARENA_X + 3});

    CHECK(has(s.say("allow " + std::to_string(other.nr())), "Bob is now allowed to access your grave."));
    CHECK(s.c->player.allowed_looter == other.nr());
    CHECK(has(s.say("allow"), "Nobody may now access your grave."));
    CHECK(s.c->player.allowed_looter == 0);
}

TEST_CASE("#bow and #wave: the character does the gesture, unless the gods keep him quiet")
{
    BlankWorld w;
    Speaker s;

    s.say("bow");
    CHECK(s.c->misc_action == DR_BOW);
    s.say("wave");
    CHECK(s.c->misc_action == DR_WAVE);
    s.c->misc_action = DR_IDLE;
    Speaker quiet({.flags = CF_SHUTUP, .x = ARENA_X + 4}, MAXPLAYER - 2);

    quiet.c->misc_action = DR_IDLE;
    CHECK(has(quiet.say("bow"), "Unknown command #bow"));
    CHECK(has(quiet.say("wave"), "Unknown command #wave"));
    CHECK(quiet.c->misc_action == DR_IDLE);
}

TEST_CASE("#emote and #me: those near read the name and the text, a quiet one only feels guilty, an invisible one is "
          "Somebody")
{
    BlankWorld w;
    Speaker s({.name = "Ann"});
    Speaker watcher({.name = "Bob", .x = ARENA_X + 2}, MAXPLAYER - 2);

    s.say("emote smiles");
    CHECK(has(all_told(watcher.ear), "Ann smiles."));
    s.say("me waves hello");
    CHECK(has(all_told(watcher.ear), "Ann waves hello."));
    CHECK(s.say("emote 100%").empty()); /* a percent sign is ignored */
    CHECK(all_told(watcher.ear).empty());

    s.c->flags |= CF_INVISIBLE;
    s.say("emote sneaks");
    CHECK(has(all_told(watcher.ear), "Somebody sneaks."));
    s.c->flags &= ~CF_INVISIBLE;

    s.c->flags |= CF_SHUTUP;
    CHECK(has(s.say("emote sings"), "You feel guilty."));
    CHECK(all_told(watcher.ear).empty());
}

TEST_CASE("#fightback: the setting flips each time and says which way")
{
    BlankWorld w;
    Speaker s;

    CHECK(has(s.say("fightback"), "Auto-Fightback disabled."));
    CHECK(s.c->player.dont_fight_back == 1);
    CHECK(has(s.say("fightback"), "Auto-Fightback enabled."));
    CHECK(s.c->player.dont_fight_back == 0);
}

TEST_CASE("#follow: whom one follows, how to stop, and who cannot be found")
{
    BlankWorld w;
    Speaker s({.name = "Ann"});
    Character leader = make_player({.name = "Bob", .x = ARENA_X + 3});

    CHECK(has(s.say("follow"), "You're not following anyone."));
    CHECK(has(s.say("follow Nobody"), "Sorry, I cannot find Nobody."));
    CHECK(has(s.say("follow Bob"), "Now following Bob."));
    CHECK(s.c->any.following == leader.nr());
    CHECK(has(s.say("follow"), "You're following Bob; type '#follow self' to stop."));
    s.c.walk_to(5, ARENA_Y);
    CHECK(has(s.say("follow Ann"), "Now following no one."));
    CHECK(s.c->any.following == 0);
    CHECK_FALSE(s.c.is_walking());

    leader->flags |= CF_INVISIBLE | CF_STAFF; /* invisibility level 2, above the follower's 1 */
    CHECK(has(s.say("follow Bob"), "Sorry, I cannot find Bob."));
    CHECK(s.c->any.following == 0);

    s.c->flags |= CF_STAFF; /* one who sees as far finds him */
    CHECK(has(s.say("follow Bob"), "Now following Bob."));
    s.c->flags &= ~CF_STAFF;
    s.say("follow self");
    leader->flags = (leader->flags & ~(unsigned long long)CF_INVISIBLE) | CF_NOWHO; /* off the #who list is as good */
    CHECK(has(s.say("follow Bob"), "Sorry, I cannot find Bob."));
}

TEST_CASE("#gold: takes coins from the purse to the hand when the hand is free, and complains otherwise")
{
    BlankWorld w;
    Speaker s;

    s.c->gold = 1050;
    CHECK(has(s.say("gold 0"), "That's not very much, is it?"));
    CHECK(has(s.say("gold 11"), "You don't have that much gold!"));
    CHECK(has(s.say("gold 10"), "You take 10G from your purse."));
    CHECK(s.c->gold == 50);
    CHECK(s.c.hand().holds_money());
    CHECK(s.c.hand().money() == 1000);
    CHECK(has(s.say("gold 1"), "Please remove the item from your mouse cursor first."));
    CHECK(s.c->gold == 50);
    s.c.hand().clear();
    s.c->gold = 300;
    CHECK(has(s.say("gold 3"), "You take 3G from your purse.")); /* all of it */
    CHECK(s.c->gold == 0);
}

TEST_CASE("#group: adding, a two-way group, removing, and who cannot be grouped")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    Speaker b({.name = "Bob", .x = ARENA_X + 3}, MAXPLAYER - 2);

    CHECK(has(a.say("group Ann"), "You're automatically part of your own group."));
    CHECK(has(a.say("group Nobody"), "Sorry, I cannot find \"Nobody\"."));
    CHECK(has(a.say("group Bob"), "Bob added to your group."));
    const std::string invited = all_told(b.ear);

    CHECK(has(invited, "You are now part of Ann's group."));
    CHECK(has(invited, "Use \"#group Ann\" to add her/him to your group."));
    CHECK(has(a.say("group"), "(not acknowledged)"));
    CHECK(has(b.say("group Ann"), "Two way group established."));
    CHECK(has(all_told(a.ear), "Two way group established."));
    const std::string list = a.say("group");

    CHECK(has(list, "Your group consists of:"));
    CHECK(has(list, "Ann"));
    CHECK(has(list, "Bob"));
    CHECK(has(list, "/"));
    CHECK(has(a.say("group Bob"), "Bob removed from your group."));
    CHECK(has(all_told(b.ear), "You are no longer part of Ann's group."));
}

TEST_CASE("#group: a monster is not a player, a far-away rank is refused, a logged-out player is dropped")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    make_npc({.name = "Rat", .x = ARENA_X + 3});
    Character mighty = make_player({.name = "Mighty", .x = ARENA_X + 5});
    Character gone = make_player({.name = "Gone", .x = ARENA_X + 7});

    CHECK(has(a.say("group Rat"), "Sorry, Rat is not a player."));
    mighty->points_tot = 100000000;
    const std::string far = a.say("group Mighty");

    CHECK(has(far, "Sorry, you cannot group with Mighty; he is "));
    CHECK(has(far, "ranks above you. Maximum distance is "));
    a.c->player.group_members[0] = gone.nr();
    gone->used = USE_NONACTIVE;
    const std::string off = a.say("group Gone");

    CHECK(has(off, "Sorry, Gone seems not to be online."));
    CHECK(has(off, "Inactive player removed from your group."));
    CHECK(a.c->player.group_members[0] == 0);

    Character hidden = make_player({.name = "Hidden", .flags = CF_STAFF | CF_INVISIBLE, .x = ARENA_X + 9});

    CHECK(has(a.say("group Hidden"), "Sorry, Hidden seems not to be online."));
    a.c->flags |= CF_STAFF; /* one who sees as far may group with him */
    CHECK(has(a.say("group Hidden"), "Hidden added to your group."));
    CHECK(a.c->player.group_members[0] == hidden.nr());
}

TEST_CASE("#group: only nine others fit (the refusal counts oneself: ten)")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});

    for (int k = 0; k < GROUP_MEMBERS; k++) {
        std::string name = "P" + std::to_string(k);
        make_player({.name = name.c_str(), .x = ARENA_X + 2 + k});

        CHECK(has(a.say("group " + name), "added to your group."));
    }
    make_player({.name = "Extra", .x = ARENA_X + 20});
    CHECK(has(a.say("group Extra"), "Sorry, I can only handle ten group members."));
}

TEST_CASE("#gtell: the group is told, the lonely and the quiet are not")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    Speaker b({.name = "Bob", .x = ARENA_X + 3}, MAXPLAYER - 2);

    CHECK(has(a.say("gtell"), "Group-Tell. Yes. group-tell it will be."));
    CHECK(has(a.say("gtell hello"), "You don't have a group to talk to!"));
    a.say("group Bob");
    b.say("group Ann");
    told(a.ear);
    told(b.ear);
    CHECK(has(a.say("gtell hello all"), "Told the group: \"hello all\""));
    CHECK(has(all_told(b.ear), "Ann group-tells: \"hello all\""));
    a.c->flags |= CF_SHUTUP;
    CHECK(has(a.say("gtell hello"), "you only produce a croaking sound."));
}

TEST_CASE("#gtell: a member who dropped the speaker is thrown out of the group")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    Speaker b({.name = "Bob", .x = ARENA_X + 3}, MAXPLAYER - 2);

    a.say("group Bob"); /* one way only */
    CHECK(has(a.say("gtell hi"), "You don't have a group to talk to!"));
    CHECK(a.c->player.group_members[0] == 0);
}

TEST_CASE("#help: the list names what one may use, one command explains itself, an unknown one is said so")
{
    BlankWorld w;
    Speaker s;
    const std::string list = s.say("help");

    CHECK(has(list, "Commands:"));
    CHECK(has(list, "afk"));
    CHECK_FALSE(has(list, "Gods:"));
    CHECK(has(list, "You can type / instead of # and shorten a command"));
    const std::string one = s.say("help afk");

    CHECK(has(one, "#afk [<message>]"));
    CHECK(has(one, "Marks you as away."));
    CHECK(has(s.say("help #gtell"), "#gtell <text>"));
    CHECK(has(s.say("help zzz"), "There is no command #zzz. #help lists them."));
    CHECK(has(s.say("help create"), "There is no command #create."));
}

TEST_CASE("#ignore and #iignore: add, list and remove, on lists of their own")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    Character bob = make_player({.name = "Bob", .x = ARENA_X + 3});
    make_npc({.name = "Rat", .x = ARENA_X + 5});

    CHECK(has(a.say("ignore Nobody"), "Sorry, I cannot find \"Nobody\"."));
    CHECK(has(a.say("ignore Ann"), "Ignoring yourself won't do you much good."));
    CHECK(has(a.say("ignore Rat"), "Sorry, Rat is not a player."));
    CHECK(has(a.say("ignore Bob"), "Bob added to your ignore group."));
    CHECK(a.c->player.ignored[0] == bob.nr());
    CHECK(a.c->player.hard_ignored[0] == 0);
    const std::string list = a.say("ignore");

    CHECK(has(list, "Your ignore group consists of:"));
    CHECK(has(list, "Bob"));
    CHECK(has(a.say("iignore Bob"), "Bob added to your ignore group."));
    CHECK(a.c->player.hard_ignored[0] == bob.nr());
    CHECK(has(a.say("ignore Bob"), "Bob removed from your ignore group."));
    CHECK(a.c->player.ignored[0] == 0);
    CHECK(has(a.say("iignore Bob"), "Bob removed from your ignore group."));
}

TEST_CASE("#ignore: the list shows its names, and only ten fit")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});

    for (int k = 0; k < IGNORED; k++) {
        std::string name = "P" + std::to_string(k);
        make_player({.name = name.c_str(), .x = ARENA_X + 2 + k});

        a.say("ignore " + name);
    }
    make_player({.name = "Extra", .x = ARENA_X + 20});
    CHECK(has(a.say("ignore Extra"), "Sorry, I can only handle ten ignore group members."));
    const std::string list = a.say("ignore");

    CHECK(has(list, "P0"));
    CHECK(has(list, "P9"));
}

TEST_CASE("#lag: three to twenty seconds, or zero to turn it off")
{
    BlankWorld w;
    Speaker s;

    CHECK(has(s.say("lag 2"), "Lag control needs a value between 3 and 20."));
    CHECK(has(s.say("lag 21"), "Lag control needs a value between 3 and 20."));
    CHECK(s.c->player.lag_threshold == 0);
    CHECK(has(s.say("lag 10"), "Lag control will turn you to stone if lag exceeds 10 seconds."));
    CHECK(s.c->player.lag_threshold == 10 * TICKS);
    CHECK(has(s.say("lag 3"), "exceeds 3 seconds"));
    CHECK(has(s.say("lag 20"), "exceeds 20 seconds"));
    CHECK(has(s.say("lag 0"), "Lag control turned off (was at 20)."));
    CHECK(s.c->player.lag_threshold == 0);
}

TEST_CASE("#noshout, #notell and #spellignore: each switches its flag and says which way")
{
    BlankWorld w;
    Speaker s;

    CHECK(has(s.say("noshout"), "You will no longer hear people #shout."));
    CHECK(s.c.has(CF_NOSHOUT));
    CHECK(has(s.say("noshout"), "You will hear people #shout."));
    CHECK_FALSE(s.c.has(CF_NOSHOUT));
    CHECK(has(s.say("notell"), "You will no longer hear people #tell you something."));
    CHECK(s.c.has(CF_NOTELL));
    CHECK(has(s.say("notell"), "You will hear if people #tell you something."));
    CHECK(has(s.say("spellignore"), "Now ignoring spell attacks."));
    CHECK(s.c.has(CF_SPELLIGNORE));
    CHECK(has(s.say("spellignore"), "Now reacting to spell attacks."));
}

TEST_CASE("#password: sets the password, up to fifteen characters, and none removes it")
{
    BlankWorld w;
    Speaker s;

    s.say("password secret");
    CHECK(password_fits("secret", s.c->passwd_hash));
    CHECK(s.c.has(CF_PASSWD));
    s.say("password abcdefghijklmnopqrst");
    CHECK(password_fits("abcdefghijklmno", s.c->passwd_hash));
    CHECK_FALSE(password_fits("abcdefghijklmnopqrst", s.c->passwd_hash));
    CHECK(has(s.say("password"), "Removed password."));
    CHECK(std::string(s.c->passwd_hash) == "");
    CHECK_FALSE(s.c.has(CF_PASSWD));
}

TEST_CASE("#shout: every player hears it, at fifty endurance, unless he turned shouts off or ignores the shouter")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    Speaker deaf({.name = "Deaf", .x = ARENA_X + 2}, MAXPLAYER - 2);
    Speaker ignorer({.name = "Ign", .x = ARENA_X + 4}, MAXPLAYER - 3);
    Speaker hearer({.name = "Hear", .x = ARENA_X + 6}, MAXPLAYER - 4);

    deaf.c->flags |= CF_NOSHOUT;
    ignorer.c->player.ignored[0] = a.c.nr();
    a.c->a_end = 100000;
    CHECK(has(a.say("shout"), "Shout. Yes. Shout it will be."));
    a.say("shout hello world");
    CHECK(a.c->a_end == 50000);
    CHECK(has(all_told(hearer.ear), "Ann shouts: \"hello world\""));
    CHECK(all_told(deaf.ear).empty());
    CHECK(all_told(ignorer.ear).empty());
    CHECK(has(a.say("shout again"), "You're too exhausted to shout!") == false);
    CHECK(has(a.say("shout once more"), "You're too exhausted to shout!"));
}

TEST_CASE("#shout: a quiet one only croaks, an invisible one is Somebody")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    Speaker hearer({.name = "Hear", .x = ARENA_X + 6}, MAXPLAYER - 4);

    a.c->a_end = 100000;
    a.c->flags |= CF_INVISIBLE;
    a.say("shout boo");
    CHECK(has(all_told(hearer.ear), "Somebody shouts: \"boo\""));
    a.c->flags &= ~CF_INVISIBLE;
    a.c->flags |= CF_SHUTUP;
    CHECK(has(a.say("shout boo"), "You try to shout, but you only produce a croaking sound."));
    CHECK(all_told(hearer.ear).empty());
}

TEST_CASE("#tell: a player tells another privately; absent, deaf, ignoring or away ones are told so")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    Speaker b({.name = "Bob", .x = ARENA_X + 3}, MAXPLAYER - 2);

    CHECK(has(a.say("tell Nobody hi"), "Unknown name: Nobody"));
    CHECK(has(a.say("tell Bob hi there"), "Told Bob: \"hi there\""));
    CHECK(has(all_told(b.ear), "Ann tells you: \"hi there\""));
    CHECK(has(a.say("tell Bob"), "I understand that you want to tell Bob something. But what?"));
    CHECK(has(a.say("tell Ann me"), "Do you like talking to yourself?"));
    b.c->flags |= CF_NOTELL;
    CHECK(has(a.say("tell Bob hi"), "Bob is not listening"));
    b.c->flags &= ~CF_NOTELL;
    b.c->player.ignored[0] = a.c.nr();
    CHECK(has(a.say("tell Bob hi"), "Bob is not listening"));
    b.c->player.ignored[0] = 0;
    b.c->player.afk = 1;
    copy_text(b.c->player.afk_text, "lunch");
    const std::string away = a.say("tell Bob hi");

    CHECK(has(away, "Bob is away from keyboard; Message:"));
    CHECK(has(away, "\"lunch\""));
    b.c->player.afk_text[0] = 0;
    CHECK(has(a.say("tell Bob hi"), "Bob is away from keyboard."));
    a.c->flags |= CF_SHUTUP;
    CHECK(has(a.say("tell Bob hi"), "you only produce a croaking sound."));
}

TEST_CASE("#tell: an invisible speaker is Somebody, unless the listener sees as far")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    Speaker b({.name = "Bob", .x = ARENA_X + 3}, MAXPLAYER - 2);

    a.c->flags |= CF_INVISIBLE | CF_STAFF;
    a.say("tell Bob boo");
    CHECK(has(all_told(b.ear), "Somebody tells you: \"boo\""));
    b.c->flags |= CF_INVISIBLE | CF_STAFF;
    a.say("tell Bob boo");
    CHECK(has(all_told(b.ear), "Ann tells you: \"boo\""));
}

TEST_CASE("#seen: how long ago a player was last on, in days, and who one may not ask about")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    Character bob = make_player({.name = "Bob", .x = ARENA_X + 3});
    make_npc({.name = "Rat", .x = ARENA_X + 5});
    make_player({.name = "Zeus", .flags = CF_GOD, .x = ARENA_X + 7});

    game().clock.set_mode(Clock::Mode::simulated);
    const int now = (int)merc_time();

    CHECK(has(a.say("seen"), "When was WHO last seen?"));
    CHECK(has(a.say("seen Nobody"), "I've never heard of Nobody."));
    CHECK(has(a.say("seen Rat"), "Rat is not a player."));
    CHECK(has(a.say("seen Zeus"), "No one knows when the gods where last seen."));
    bob->logout_date = now;
    CHECK(has(a.say("seen Bob"), "Bob was last seen earlier today."));
    bob->logout_date = now - 24 * 3600;
    CHECK(has(a.say("seen Bob"), "Bob was last seen yesterday."));
    bob->logout_date = now - 2 * 24 * 3600;
    CHECK(has(a.say("seen Bob"), "Bob was last seen the day before yesterday."));
    bob->logout_date = now - 9 * 24 * 3600;
    CHECK(has(a.say("seen Bob"), "Bob was last seen 9 days ago."));
    CHECK(has(a.say("seen " + std::to_string(bob.nr())), "I've never heard of"));
    game().clock.set_mode(Clock::Mode::real);
}

TEST_CASE("#time: the Astonian date with its ordinal endings and the season")
{
    struct Row {
        int day; /* of the year, from 0 */
        const char *date;
    };
    const Row rows[] = {{0, "1st of the 1st"},   {1, "2nd of the 1st"},    {2, "3rd of the 1st"},
                        {3, "4th of the 1st"},   {19, "20th of the 1st"},  {20, "21st of the 1st"},
                        {21, "22nd of the 1st"}, {22, "23rd of the 1st"},  {23, "24th of the 1st"},
                        {27, "28th of the 1st"}, {28, "1st of the 2nd"},   {56, "1st of the 3rd"},
                        {84, "1st of the 4th"},  {299, "20th of the 11th"}};
    BlankWorld w;
    Speaker s;

    globals()->mdtime = 13 * 3600 + 5 * 60;
    globals()->mdyear = 77;
    for (const Row &r : rows) {
        INFO("day ", r.day);
        globals()->mdday = r.day;
        const std::string text = s.say("time");

        CHECK(has(text, std::string("It's 13:05 on the ") + r.date + " month of the year 77.\n"));
        CHECK(has(text, std::string("It is ") + season_name(season_of(r.day)) + ".\n"));
    }
}

TEST_CASE("#who: lists the players online")
{
    BlankWorld w;
    Speaker a({.name = "Ann"});
    make_player({.name = "Bob", .x = ARENA_X + 3});
    const std::string text = a.say("who");

    CHECK(has(text, "Ann"));
    CHECK(has(text, "Bob"));
}

TEST_CASE(
        "#purple and #skua: a player the priest has just asked may join the Purple One, and leave it after thirty days")
{
    BlankWorld w;
    Speaker s;

    globals()->ticker = 100000000;
    CHECK(has(s.say("purple"), "Hmm. Nothing happened."));
    s.c->player.purple_asked = globals()->ticker;
    const std::string text = s.say("purple");

    CHECK(has(text, "THE GOD OF THE PURPLE WELCOMES YOU, MORTAL!"));
    CHECK((s.c->kindred & KIN_PURPLE) != 0u);
    CHECK(s.c->temple_x == 558);
    CHECK(s.c->temple_y == 542);
    CHECK(has(s.say("purple"), "Hmm. Nothing happened.")); /* already purple */

    s.c->player.attack_time = globals()->ticker - minutes(60) * 24 * 29;
    CHECK(has(s.say("skua"), "You have 1 days of penance left."));
    s.c->player.attack_time = globals()->ticker - minutes(60) * 24 * 30;
    CHECK(has(s.say("skua"), "THE GOD SKUA WELCOMES YOU, MORTAL!"));
    CHECK((s.c->kindred & KIN_PURPLE) == 0u);
    CHECK(s.c->temple_x == 512);
    CHECK(s.c->temple_y == 512);
    CHECK(s.c->player.attack_time == 0u);
    CHECK(has(s.say("skua"), "Hmm. Nothing happened."));
}

TEST_CASE("#purple: asking more than a minute ago is too late")
{
    BlankWorld w;
    Speaker s;

    globals()->ticker = 100000;
    s.c->player.purple_asked = globals()->ticker - minutes(1);
    CHECK(has(s.say("purple"), "Hmm. Nothing happened."));
    CHECK((s.c->kindred & KIN_PURPLE) == 0u);
}

TEST_CASE("#sort: the backpack is put in the order asked for, and with no order only by value")
{
    BlankWorld w;
    Speaker s;
    Item cheap = carry_item(s.c, Carried::pack, 0, {.name = "cheap", .value = 5});
    Item dear = carry_item(s.c, Carried::pack, 3, {.name = "dear", .value = 500});

    s.say("sort");
    CHECK(s.c->item[0] == (unsigned)dear.nr());
    CHECK(s.c->item[1] == (unsigned)cheap.nr());
    CHECK(s.c->item[3] == 0u);
}
