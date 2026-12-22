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
 * What an NPC says to someone who talks near it (game/npc/conversation.cpp):
 * the word that calms it, whom it does not talk to, how a sentence is read,
 * and the answers that are more than a text.
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "app/game.h"
#include "game/npc/conversation.h"
#include "game/world/area.h"

#include "fixture.h"

namespace {

/* a talkative NPC and a player beside it, who hears its answers */
struct Chat {
    BlankWorld w;
    Character player, npc;
    Listener ear{MAXPLAYER - 1};

    Chat()
    {
        player = make_player({.name = "Ann"});
        npc = make_npc({.name = "Bob", .x = ARENA_X + 1, .y = ARENA_Y});
        npc->npc.talkative = 1;
        copy_text(npc->npc.stop_keyword, "peace");
        ear.attach(player.nr());
    }
    /* what the NPC answers to the player's words; "" for nothing */
    std::string says(const std::string &words)
    {
        npc.as_npc().hear(player, words.c_str());
        return all_told(ear);
    }
};

} // namespace

TEST_CASE("NPC chat: a merchant says how to trade with him, anyone else that he is none")
{
    Chat t;

    for (const char *words : {"buy", "sell", "shop"}) {
        INFO(words);
        t.npc->flags &= ~(unsigned long long)CF_MERCHANT;
        CHECK(has(t.says(words), "I'm not a merchant, Ann."));
        t.npc->flags |= CF_MERCHANT;
        CHECK(has(t.says(words), "Hold down ALT and right click on me to buy or sell, Ann."));
    }
}

TEST_CASE("NPC chat: a greeting is answered with the NPC's own, if it has one that is no command")
{
    Chat t;

    CHECK(t.says("hello").empty());
    copy_text(t.npc->npc.say_greeting, "#stand");
    CHECK(t.says("hello").empty());
    copy_text(t.npc->npc.say_greeting, "Good day, %s.");
    CHECK(has(t.says("hello"), "Good day, Ann."));
}

TEST_CASE("NPC chat: the priest has only a short greeting for a follower of the Purple One")
{
    Chat t;

    copy_text(t.npc->npc.say_greeting, "Skua be with you, %s.");
    for (bool priest : {false, true}) {
        for (bool purple : {false, true}) {
            INFO("priest ", priest, " purple ", purple);
            t.npc->temp = priest ? CT_PRIEST : FIXTURE_CHAR_TEMPLATE;
            t.player->kindred = (int)(KIN_MERCENARY | (purple ? KIN_PURPLE : 0));
            const std::string answer = t.says("hello");
            CHECK(has(answer, "Greetings, Ann!") == (priest && purple));
            CHECK(has(answer, "Skua be with you, Ann.") == !(priest && purple));
        }
    }
}

TEST_CASE("NPC chat: case, punctuation and the NPC's name do not hide a word")
{
    Chat t;

    copy_text(t.npc->npc.say_greeting, "Good day, %s.");
    for (const char *words : {"Hello", "HELLO!", "hello, Bob!", "\"hello\"", "h-e-l-l-o", "hi", "greetings"}) {
        INFO(words);
        CHECK(has(t.says(words), "Good day, Ann."));
    }
    CHECK(t.says("hell o").empty());
}

TEST_CASE("NPC chat: a word has at most 39 letters; the next one is lost and a new word begins")
{
    Chat t;
    const std::string word(39, 'x');

    CHECK(has(t.says(word + "xbye Bob!"), "Goodbye, Ann."));
    CHECK_FALSE(has(t.says(word + "bye Bob!"), "Goodbye"));
}

TEST_CASE("NPC chat: an NPC that is not talkative answers only who names it, and says so when it has no answer")
{
    Chat t;

    t.npc->npc.talkative = 0;
    CHECK(t.says("bye").empty());
    CHECK(has(t.says("bye Bob"), "Goodbye, Ann."));
    CHECK(t.says("xyzzy").empty());
    CHECK(has(t.says("xyzzy Bob"), "I don't know about that."));
}

TEST_CASE("NPC chat: its stop word makes it forget its enemies and what it was doing")
{
    Chat t;
    auto rage = [&] {
        for (int n = 0; n < ENEMIES; n++) {
            t.npc->npc_state.enemies[n] = 40 + n;
        }
        t.npc->attack_cn = 40;
        t.npc->goto_x = 5;
        t.npc->goto_y = 6;
        t.npc->misc_action = DR_USE;
        t.npc->npc_state.invisible_attack = 1;
        t.npc->npc_state.stop_time = 0;
        globals()->ticker = 1234;
    };
    auto enemies = [&] {
        int n = 0;
        for (int k = 0; k < ENEMIES; k++) {
            n += t.npc->npc_state.enemies[k] != 0;
        }
        return n;
    };

    rage();
    CHECK(t.says("peace now").empty()); /* the word alone, nothing around it */
    CHECK(enemies() == ENEMIES);
    CHECK(t.npc->attack_cn == 40);

    CHECK(t.says("Peace").empty()); /* it has nothing to say to that */
    CHECK(enemies() == 0);
    CHECK(t.npc->attack_cn == 0);
    CHECK(t.npc->goto_x == 0);
    CHECK(t.npc->goto_y == 0);
    CHECK(t.npc->misc_action == 0);
    CHECK(t.npc->npc_state.invisible_attack == 0);
    CHECK(t.npc->npc_state.stop_time == 1234);

    rage();
    copy_text(t.npc->npc.stop_reply, "So be it.");
    CHECK(has(t.says("peace"), "So be it."));
    CHECK(enemies() == 0);
}

TEST_CASE("NPC chat: it does not talk to an enemy, unless the enemy is its master")
{
    Chat t;

    CHECK(has(t.says("bye"), "Goodbye, Ann."));
    for (int slot : {0, ENEMIES - 1}) {
        INFO("slot ", slot);
        t.npc->npc_state.enemies[slot] = (7 << 16) | t.player.nr(); /* the upper half is its identity */
        CHECK(t.says("bye").empty());
        t.npc->npc_state.master = t.player.nr();
        CHECK(has(t.says("bye"), "Goodbye, Ann."));
        t.npc->npc_state.master = 0;
        t.npc->npc_state.enemies[slot] = 0;
    }
    copy_text(t.npc->npc.stop_reply, "So be it.");
    t.npc->npc_state.enemies[0] = t.player.nr();
    CHECK(has(t.says("peace"), "So be it.")); /* the stop word works all the same */
}

TEST_CASE("areas: a place is told with every area it lies in, each with its own preposition or article")
{
    BlankWorld w;
    Character c = make_npc({.name = "Bob", .x = 105, .y = 105});

    game().areas.list = {{100, 100, 110, 110, "Aston", 0},
                         {100, 100, 110, 110, "Temple", 1},
                         {100, 100, 110, 110, "Temple Street", 2},
                         {100, 100, 110, 110, "Gate", 3},
                         {106, 100, 110, 110, "Tavern", 1}};
    CHECK(std::string(get_area_m(105, 105, 1)) == "in Aston, in the Temple, in on Temple Street, in at Gate");
    CHECK(std::string(c.area_name(1)) == "In Aston, in the Temple, in on Temple Street, in at Gate");
    CHECK(std::string(get_area_m(105, 105, 0)) == "Aston, Temple, Temple Street, Gate");
    CHECK(std::string(c.area_name(0)) == "Aston, Temple, Temple Street, Gate");

    game().areas.list = {{100, 200, 110, 210, "Aston", 0}}; /* both corners are inside */
    for (auto [x, y, inside] : {std::tuple{100, 200, true},
                                {110, 210, true},
                                {99, 205, false},
                                {111, 205, false},
                                {105, 199, false},
                                {105, 211, false}}) {
        INFO(x, ",", y);
        c->x = (short)x;
        c->y = (short)y;
        CHECK(std::string(get_area_m(x, y, 1)) == (inside ? "in Aston" : ""));
        CHECK(std::string(get_area_m(x, y, 0)) == (inside ? "Aston" : ""));
        CHECK(std::string(c.area_name(1)) == (inside ? "In Aston" : ""));
        CHECK(std::string(c.area_name(0)) == (inside ? "Aston" : ""));
    }
}
