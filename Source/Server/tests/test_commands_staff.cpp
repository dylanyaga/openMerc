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
 * The staff's, the Purple of Honour leaders' and the creators' # commands
 * (game/commands/staff.cpp, poh_leader.cpp, creator.cpp), said on a blank
 * world, with who may say them and what each one does.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "game/commands/chat_command.h"
#include "game/quests/quests.h"

#include "fixture.h"
#include "command_speaker.h"

TEST_CASE("staff commands: a plain player does not know them, a staff member does")
{
    BlankWorld w;
    Speaker p({.name = "Pat"});

    CHECK(has(p.say("announce hi"), "Unknown command #announce"));
    CHECK(has(p.say("caution hi"), "Unknown command #caution"));
    CHECK(has(p.say("stell hi"), "Unknown command #stell"));
    CHECK(has(p.say("shutup Pat"), "Unknown command #shutup"));
    CHECK(has(p.say("info Pat"), "Unknown command #info"));
    CHECK(has(p.say("poh Pat"), "Unknown command #poh"));
}

TEST_CASE("#announce and #caution: every player reads it, in green or in red, with the author named to those who see "
          "as far")
{
    BlankWorld w;
    Speaker st({.name = "Sam", .flags = CF_STAFF});
    Speaker p({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);
    Speaker imp({.name = "Ivy", .flags = CF_IMP, .x = ARENA_X + 5}, MAXPLAYER - 3);
    /* the one line he was told, after its colour's number */
    auto line = [](Speaker &who) {
        std::string all;

        for (const merc_Envelope &e : messages(who.ear)) {
            if (e.which_body == merc_Envelope_log_tag) {
                all += std::to_string(e.body.log.font) + e.body.log.text;
            }
        }
        return all;
    };

    line(p); /* what the arrivals said */
    line(imp);
    st.say("announce Hello all");
    CHECK(line(p) == "2Hello all\n");
    CHECK(line(imp) == "2[Sam] Hello all\n");
    st.say("caution Careful");
    CHECK(line(p) == "0Careful\n");
    CHECK(line(imp) == "0[Sam] Careful\n");
}

TEST_CASE("#announce and #caution without a text: the speaker is asked for one and nobody else hears anything")
{
    BlankWorld w;
    Speaker st({.name = "Sam", .flags = CF_STAFF});
    Speaker p({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);

    all_told(p.ear); /* what the arrivals said */
    CHECK(has(st.say("announce"), "what do you want to tell all players?"));
    CHECK(has(st.say("caution"), "what do you want to warn all players of?"));
    CHECK(all_told(p.ear).empty());
}

TEST_CASE("#announce: an invisible staff member's text reaches only those who see as far, and with the name for equals")
{
    BlankWorld w;
    Speaker st({.name = "Sam", .flags = CF_STAFF | CF_INVISIBLE});
    Speaker p({.name = "Pat", .x = ARENA_X + 3}, MAXPLAYER - 2);
    Speaker other({.name = "Ola", .flags = CF_STAFF, .x = ARENA_X + 5}, MAXPLAYER - 3);

    st.say("announce secret");
    CHECK(all_told(p.ear).empty());
    CHECK(has(all_told(other.ear), "[Sam] secret"));
}

TEST_CASE("#stell: only staff, imps and usurpers hear it, unless they turned staff talk off")
{
    BlankWorld w;
    Speaker st({.name = "Sam", .flags = CF_STAFF});
    Speaker other({.name = "Ola", .flags = CF_STAFF, .x = ARENA_X + 3}, MAXPLAYER - 2);
    Speaker off({.name = "Off", .flags = CF_STAFF | CF_NOSTAFF, .x = ARENA_X + 5}, MAXPLAYER - 3);
    Speaker p({.name = "Pat", .x = ARENA_X + 7}, MAXPLAYER - 4);

    CHECK(has(st.say("stell"), "Staff-Tell. Yes. staff-tell it will be."));
    st.say("stell meeting at six");
    CHECK(has(all_told(other.ear), "Sam staff-tells: \"meeting at six\""));
    CHECK(all_told(off.ear).empty());
    CHECK(all_told(p.ear).empty());
    st.c->flags |= CF_SHUTUP;
    CHECK(has(st.say("stell hush"), "you only produce a croaking sound."));
}

TEST_CASE("#shutup: toggles a player's voice; staff's use is reported to imps")
{
    BlankWorld w;
    Speaker st({.name = "Sam", .flags = CF_STAFF});
    Speaker imp({.name = "Ivy", .flags = CF_IMP, .x = ARENA_X + 3}, MAXPLAYER - 2);
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 5});

    st.say("shutup " + std::to_string(pat.nr()));
    CHECK(pat.has(CF_SHUTUP));
    CHECK(has(all_told(imp.ear), "Sam set Pat on shutup (just for info)."));
    st.say("shutup " + std::to_string(pat.nr()));
    CHECK_FALSE(pat.has(CF_SHUTUP));
    CHECK(has(all_told(imp.ear), "Sam set Pat off shutup (just for info)."));
    CHECK(has(st.say("shutup 99999"), "does not exist"));
}

TEST_CASE("#shutup: an imp's use is not reported")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Speaker other({.name = "Ola", .flags = CF_IMP, .x = ARENA_X + 3}, MAXPLAYER - 2);
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 5});

    imp.say("shutup " + std::to_string(pat.nr()));
    CHECK(pat.has(CF_SHUTUP));
    CHECK(all_told(other.ear).find("just for info") == std::string::npos);
}

TEST_CASE("#info: a staff member sees a player's rank and stats, not a monster's or a god's")
{
    BlankWorld w;
    Speaker st({.name = "Sam", .flags = CF_STAFF});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 5});
    Character zeus = make_player({.name = "Zeus", .flags = CF_GOD, .x = ARENA_X + 7});

    const std::string text = st.say("info " + std::to_string(pat.nr()));

    CHECK(has(text, "Pat"));
    CHECK(has(text, "Pts/need="));
    CHECK(has(text, "HP="));
    CHECK(has(text, "Speed="));
    CHECK_FALSE(has(text, "Killed ")); /* only imps see the kill counts */
    CHECK(has(st.say("info " + std::to_string(rat.nr())), "Access denied."));
    CHECK(has(st.say("info " + std::to_string(zeus.nr())), "Access denied."));
    CHECK(has(st.say("info 99999"), "There's no such character."));
}

TEST_CASE("#info: an imp also sees kill counts, the character number and a monster's template")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 5});

    pat->player.kills_below = 4;
    const std::string text = imp.say("info " + std::to_string(pat.nr()));

    CHECK(has(text, "Killed 4 NPCs below rank"));
    CHECK(has(text, "(" + std::to_string(pat.nr()) + ")"));
    CHECK(has(text, "Online Time"));
    CHECK(has(imp.say("info " + std::to_string(rat.nr())), " Temp="));
}

TEST_CASE("#info: an imp sees how many black candles a player has handed in")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    const Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    Quest candles;

    candles.number = 1;
    candles.objectives = {{.goal = QuestGoal::bring, .text = "Black Candle", .count = 1, .item = IT_BLACKCANDLE}};
    game().quests->book = QuestBook({candles});
    CHECK(has(imp.say("info " + std::to_string(pat.nr())), " 0 candles returned."));
    game().quests->log.entry(pat, 1).times_done = 3;
    CHECK(has(imp.say("info " + std::to_string(pat.nr())), " 3 candles returned."));
}

TEST_CASE("#who (staff): lists players with their numbers and hides what the speaker may not see")
{
    BlankWorld w;
    Speaker st({.name = "Sam", .flags = CF_STAFF});
    make_player({.name = "Pat", .x = ARENA_X + 3});
    make_player({.name = "Hid", .flags = CF_NOWHO, .x = ARENA_X + 5});

    const std::string text = st.say("who");

    CHECK(has(text, "Sam"));
    CHECK(has(text, "Pat"));
    CHECK_FALSE(has(text, "Hid"));
    CHECK(has(text, "2 players online."));
}

TEST_CASE("#who (imp): also shows who asked not to be listed")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    make_player({.name = "Hid", .flags = CF_NOWHO, .x = ARENA_X + 5});

    CHECK(has(imp.say("who"), "Hid"));
}

TEST_CASE("#look: a staff member looks at a character from anywhere")
{
    BlankWorld w;
    Speaker st({.name = "Sam", .flags = CF_STAFF});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 30});

    const std::string text = st.say("look " + std::to_string(pat.nr()));
    CHECK(has(text, "is a Mercenary."));
}

TEST_CASE("#poh and #pol: a leader of the Purple of Honour toggles the flags; others do not know the words")
{
    BlankWorld w;
    Speaker leader({.name = "Lea", .flags = CF_POH_LEADER});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    leader.say("poh " + std::to_string(pat.nr()));
    CHECK(pat.has(CF_POH));
    leader.say("poh " + std::to_string(pat.nr()));
    CHECK_FALSE(pat.has(CF_POH));
    leader.say("pol " + std::to_string(pat.nr()));
    CHECK(pat.has(CF_POH_LEADER));
    CHECK(has(leader.say("poh 99999"), "does not exist"));
}

TEST_CASE("#poh: a god may use it too, an ordinary player may not")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    god.say("poh " + std::to_string(pat.nr()));
    CHECK(pat.has(CF_POH));
    god.c->flags &= ~CF_GOD;
    CHECK(has(god.say("poh " + std::to_string(pat.nr())), "Unknown command #poh"));
}

TEST_CASE("#light: only a creator may ask for every light to be recomputed")
{
    BlankWorld w;
    Speaker p({.name = "Pat"});

    CHECK(has(p.say("light"), "Unknown command #light"));
    p.c->flags |= CF_GOD | CF_CREATOR;
    CHECK(p.say("light").find("Unknown command") == std::string::npos);
}
