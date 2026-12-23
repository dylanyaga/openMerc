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

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "core/effects.h"
#include "core/numbers.h"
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

/* ---- the keyword table ---- */

namespace {

constexpr int AREA_ASTON = 4, AREA_STRONGHOLD = 16, AREA_ALL = 12345; /* know_area (AR_* in conversation.cpp) */

std::vector<Conversation::Row> table()
{
    std::vector<Conversation::Row> rows;
    Conversation::Row row;

    for (int n = 0; Conversation::row(n, row); n++) {
        rows.push_back(row);
    }
    return rows;
}

/* the row's words, each as change makes it, with its marks and the NPC's name if it asks for them */
std::string spoken(
        const Conversation::Row &row,
        const std::function<std::string(std::string)> &change = [](std::string w) { return w; })
{
    std::string s, marks;

    for (int k = 0; row.words[k]; k++) {
        const char *word = row.words[k];
        if (word[1]) {
            s += change(word + 1) + " ";
        } else if (word[0] == '$') {
            s += "Bob ";
        } else {
            marks += word[0];
        }
    }
    return s + marks;
}

/* the NPC knows just enough for the row */
void learn(Chat &t, const Conversation::Row &row)
{
    t.npc->npc.knowledge = row.value;
    t.npc->npc.know_area = row.area;
    t.npc->temp = (unsigned short)(row.temp ? row.temp : FIXTURE_CHAR_TEMPLATE);
}

/* the row's text as the player hears it (300 characters at most) */
std::string heard(const Conversation::Row &row)
{
    char buf[1024];

    snprintf(buf, sizeof(buf), row.answer, "Ann");
    return "Bob: \"" + std::string(buf).substr(0, 300) + "\"\n";
}

} // namespace

TEST_CASE("NPC chat: every row of the table is answered with its text by an NPC who knows it, when its words are said")
{
    Chat t;
    int texts = 0;

    for (const Conversation::Row &row : table()) {
        if (row.special) {
            continue;
        }
        INFO(spoken(row));
        learn(t, row);
        CHECK(t.says(spoken(row)) == heard(row));
        texts++;
    }
    CHECK(texts > 0);
}

TEST_CASE("NPC chat: capitals, fill words, dashes and words that mean the same make no difference to any row")
{
    const char *const same[][2] = {{"what", "whats"},     {"what", "which"},     {"where", "wheres"},
                                   {"danger", "enemies"}, {"thief", "thieves"},  {"hello", "hail"},
                                   {"bye", "goodbye"},    {"who", "whos"},       {"thank", "thanks"},
                                   {"exit", "leave"},     {"start", "starting"}, {"place", "point"}};
    const std::function<std::string(std::string)> changes[] = {
            [](std::string w) {
                std::transform(w.begin(), w.end(), w.begin(), toupper);
                return w;
            },
            [](std::string w) { return "oh, the " + w + " of - that"; },
            [&](std::string w) {
                for (auto &pair : same) {
                    if (w == pair[0]) {
                        return std::string(pair[1]);
                    }
                }
                return w;
            }};
    Chat t;

    for (const Conversation::Row &row : table()) {
        if (row.special) {
            continue;
        }
        learn(t, row);
        for (const auto &change : changes) {
            const std::string words = spoken(row, change);
            INFO(words);
            CHECK(t.says(words) == heard(row));
        }
    }
}

TEST_CASE("NPC chat: a row is not known to an NPC with less knowledge, of another area or another template")
{
    const std::vector<Conversation::Row> rows = table();
    Chat t;
    /* the NPC says the row's text, though no row it knows has it */
    auto knows_it_anyway = [&](const Conversation::Row &row) {
        for (const Conversation::Row &other : rows) {
            if (!other.special && std::string(other.answer) == row.answer && t.npc->npc.knowledge >= other.value &&
                (other.area == 0 || other.area == t.npc->npc.know_area) && (!other.temp || other.temp == t.npc->temp)) {
                return false;
            }
        }
        return t.says(spoken(row)) == heard(row);
    };

    for (const Conversation::Row &row : rows) {
        if (row.special) {
            continue;
        }
        INFO(spoken(row));
        learn(t, row);
        t.npc->npc.knowledge--;
        CHECK_FALSE(knows_it_anyway(row));
        learn(t, row);
        if (row.area) { /* (area 0 is general knowledge) */
            t.npc->npc.know_area = 99;
            CHECK_FALSE(knows_it_anyway(row));
        }
        learn(t, row);
        if (row.temp) {
            t.npc->temp = FIXTURE_CHAR_TEMPLATE;
            CHECK_FALSE(knows_it_anyway(row));
        }
    }

    t.npc->temp = FIXTURE_CHAR_TEMPLATE;
    t.npc->npc.know_area = 99;
    CHECK(t.says("where is the tavern?").empty());
    t.npc->npc.know_area = AREA_ALL;
    CHECK(has(t.says("where is the tavern?"), "The tavern lies in the north part of the city"));
    CHECK(has(t.says("where is the mine?"), "The mine is north of the Temple of Skua."));
}

TEST_CASE("NPC chat: how sure it must be: a needed word counts 3, a welcome one 2, a mark 1; a word it does not expect "
          "costs 1, a welcome one or a mark that is missing 1, a needed one 5")
{
    Chat t;
    const struct {
        const char *words;
        int sure; /* it answers when this many words it does not expect are fewer */
        const char *answer;
    } rows[] = {
            {"where tavern ?", 7, "The tavern lies"},            /* 3 + 3 + 1 */
            {"where tavern", 5, "The tavern lies"},              /* 3 + 3 - 1 */
            {"where haunted castle ?", 9, "The Haunted Castle"}, /* 3 + 2 + 3 + 1 */
            {"where castle ?", 6, "The Haunted Castle"},         /* 3 - 1 + 3 + 1 */
            {"tavern ?", 0, "The tavern lies"},                  /* 3 + 1 - 5 */
            {"bye", 1, "Goodbye, Ann."},                         /* 3 - 1 - 1 */
            {"bye !", 3, "Goodbye, Ann."},
            {"bye ! Bob", 5, "Goodbye, Ann."},
    };

    t.npc->npc.know_area = AREA_ASTON;
    for (const auto &r : rows) {
        INFO(r.words);
        std::string words = r.words;
        for (int n = 0; n <= r.sure; n++) {
            INFO(n, " more words");
            CHECK(has(t.says(words), r.answer) == (n < r.sure));
            words = "banana " + words;
        }
    }
}

TEST_CASE("NPC chat: of a sentence it reads the first twenty words")
{
    Chat t;
    std::string filled = "bye", words = "bye";

    for (int n = 0; n < 19; n++) {
        filled += " the a"; /* fill words do not count */
    }
    CHECK(has(t.says(filled), "Goodbye, Ann."));
    for (int n = 0; n < 18; n++) {
        words += " banana";
    }
    CHECK(has(t.says(words + " Bob"), "I don't know about that.")); /* its name after nineteen words is noted */
    CHECK(t.says(words + " banana Bob").empty());                   /* after twenty it is not */
}

TEST_CASE("NPC chat: what it answers and what it cannot answer is logged")
{
    Chat t;

    CHECK(has(logged([&] { t.says("bye"); }), "answered \"bye\" with \"Goodbye, %s.\""));
    CHECK(has(logged([&] { t.says("buy"); }), "answered \"buy\" with special 2"));
    CHECK(has(logged([&] { t.says("banana"); }), "Could not answer \"banana\"."));
    t.npc->npc.talkative = 0;
    CHECK(logged([&] { t.says("banana"); }).empty());
}

/* ---- about itself and the world ---- */

TEST_CASE("NPC chat: how are you: fine above 55 percent of its hitpoints, not so good above 25, else dying")
{
    Chat t;
    const struct {
        int hp;
        const char *answer;
    } rows[] = {{200000, "I'm fine, Ann."},
                {110001, "I'm fine, Ann."},
                {110000, "I don't feel so good, Ann."},
                {50001, "I don't feel so good, Ann."},
                {50000, "I'm dying!!"}};

    t.npc->hp[ST_TOTAL] = 200;
    for (const auto &r : rows) {
        INFO("hitpoints ", r.hp);
        t.npc->a_hp = r.hp;
        CHECK(has(t.says("how are you?"), r.answer));
    }
}

TEST_CASE("NPC chat: who and where it is, and the day and the time")
{
    Chat t;

    CHECK(has(t.says("who are you?"), "I am Bob."));
    game().areas.list = {{ARENA_X, ARENA_Y, ARENA_X + 5, ARENA_Y + 5, "Temple", 1}};
    CHECK(has(t.says("where are you?"), "In the Temple"));
    CHECK(has(t.says("where am i?"), "In the Temple"));

    globals()->mdyear = 7;
    for (auto [day, text] : {std::pair{1, "1st"},
                             {2, "2nd"},
                             {3, "3rd"},
                             {4, "4th"},
                             {11, "11th"},
                             {21, "21st"},
                             {112, "112th"},
                             {122, "122nd"}}) {
        INFO("day ", day);
        globals()->mdday = day;
        globals()->mdtime = 5 * 3600 + 7 * 60 + 59;
        CHECK(has(t.says("what time?"),
                  "Today is the " + std::string(text) + " day of the Year 7. It is 5:07 Astonian Standard Time."));
    }
}

/* ---- companions ---- */

namespace {

/* a ghost companion; the player is nothing to it, its master, or of a kindred it obeys */
struct Companion : Chat {
    enum Speaker {
        stranger,
        master,
        kindred
    };

    Companion()
    {
        npc->temp = CT_COMPANION;
        npc->npc.special_sub = KIN_PURPLE;
        npc->npc_state.exp_earned = 1; /* (an odd number: it does obey its kindred) */
        define_char_template(CT_COMPANION, {.name = "Companion"});
    }
    void speaker_is(Speaker s)
    {
        npc->npc_state.master = s == master ? player.nr() : 0;
        player->kindred = (int)(KIN_MERCENARY | KIN_MALE | (s == kindred ? KIN_PURPLE : 0));
    }
    void be_busy()
    {
        for (int n = 0; n < ENEMIES; n++) {
            npc->npc_state.enemies[n] = 4000 + n;
        }
        npc->attack_cn = 4000;
        npc->goto_x = 5;
        npc->goto_y = 6;
        npc->misc_action = DR_USE;
        npc->npc_state.invisible_attack = 1;
        npc->npc_state.stop_time = 0;
        npc->npc_state.follow_target = 0;
        npc->npc.rest_pos = 77;
        npc->npc.rest_dir = 0;
        npc->dir = DX_LEFT;
        globals()->ticker = 1234;
    }
    int enemies()
    {
        int n = 0;
        for (int k = 0; k < ENEMIES; k++) {
            n += npc->npc_state.enemies[k] != 0;
        }
        return n;
    }
    bool dropped_all()
    {
        return enemies() == 0 && !npc->attack_cn && !npc->goto_x && !npc->goto_y && !npc->misc_action;
    }
    bool still_busy()
    {
        return enemies() == ENEMIES && npc->attack_cn == 4000 && npc->goto_x == 5 && npc->goto_y == 6 &&
               npc->misc_action == DR_USE;
    }
};

} // namespace

TEST_CASE("a companion's orders: follow and wait only from its master, stop from its kindred too, none from a stranger")
{
    Companion t;
    const struct {
        const char *words, *answer;
        bool kindred_may;
    } rows[] = {{"follow", "Yes, Ann!", false}, {"wait", "Yes, Ann!", false}, {"stop", "Yes master Ann!", true}};

    for (const auto &r : rows) {
        INFO(r.words);
        for (auto s : {Companion::stranger, Companion::kindred, Companion::master}) {
            INFO("speaker ", (int)s);
            const bool obeys = s == Companion::master || (s == Companion::kindred && r.kindred_may);
            t.speaker_is(s);
            t.be_busy();
            CHECK(has(t.says(r.words), r.answer) == obeys);
            CHECK(t.dropped_all() == obeys);
            CHECK(t.still_busy() == !obeys);
        }
    }

    t.npc->npc_state.exp_earned = 2; /* legacy: its kindred only counts while its experience is odd */
    t.speaker_is(Companion::kindred);
    t.be_busy();
    CHECK(t.says("stop").empty());
    CHECK(t.still_busy());
}

TEST_CASE("a companion's orders: what each one makes it do")
{
    Companion t;

    t.speaker_is(Companion::master);
    t.be_busy();
    t.says("follow");
    CHECK(t.npc->npc_state.follow_target == t.player.nr());
    CHECK(t.npc->npc.rest_pos == 0);
    CHECK(t.npc->npc_state.stop_time == 0);

    t.says("wait");
    CHECK(t.npc->npc_state.follow_target == 0);
    CHECK(t.npc->npc.rest_pos == XY2M(ARENA_X + 1, ARENA_Y));
    CHECK(t.npc->npc.rest_dir == DX_LEFT);

    t.be_busy();
    t.says("stop");
    CHECK(t.npc->npc_state.stop_time == 1234);
    CHECK(t.npc->npc_state.invisible_attack == 0);
    CHECK(t.npc->npc.rest_pos == 77);
}

TEST_CASE("a companion's orders: move takes it up to four tiles away each way")
{
    Companion t;
    int left = 0, right = 0, up = 0, down = 0;

    for (auto s : {Companion::master, Companion::kindred}) {
        t.speaker_is(s);
        t.be_busy();
        CHECK(has(t.says("move"), "Yes master Ann!"));
        CHECK(t.npc->attack_cn == 0);
        CHECK(t.npc->misc_action == 0);
    }
    for (int seed = 1; seed <= 200; seed++) {
        srandom(seed);
        t.says("move");
        const int dx = t.npc->goto_x - t.npc->x, dy = t.npc->goto_y - t.npc->y;
        left = std::min(left, dx);
        right = std::max(right, dx);
        up = std::min(up, dy);
        down = std::max(down, dy);
    }
    CHECK(left == -4);
    CHECK(right == 4);
    CHECK(up == -4);
    CHECK(down == 4);

    t.speaker_is(Companion::stranger);
    t.be_busy();
    CHECK(t.says("move").empty());
    CHECK(t.still_busy());
}

TEST_CASE("a companion's orders: attack goes for the nearest one of that name, less than 40 tiles away")
{
    Companion t;
    Character far = make_npc({.name = "Rat", .x = ARENA_X + 1 + 30, .y = ARENA_Y + 9});
    Character next = make_npc({.name = "Rat", .x = ARENA_X + 1 + 30, .y = ARENA_Y + 8});
    Character body = make_npc({.name = "Rat", .x = ARENA_X + 3, .y = ARENA_Y});
    Character away = make_player({.name = "Rat", .x = ARENA_X + 4, .y = ARENA_Y});

    copy_text(next->reference, "the big rat");
    body->flags = CF_BODY;
    away->used = USE_NONACTIVE;
    for (auto s : {Companion::master, Companion::kindred}) {
        t.speaker_is(s);
        t.npc->attack_cn = 0;
        CHECK(has(t.says("attack rAT"), "Yes Ann, I will kill the big rat!"));
        CHECK(t.npc->attack_cn == next.nr());
        CHECK(t.npc->npc_state.enemies[0] == (next.nr() | (next.identity() << 16)));
    }

    game().map.remove(next); /* 39 tiles away; the other is 39 as well, then 40 */
    next->used = USE_EMPTY;
    t.npc->attack_cn = 0;
    CHECK(has(t.says("attack  Rat"), "I will kill Rat!"));
    CHECK(t.npc->attack_cn == far.nr());
    far->y++;
    t.npc->attack_cn = 0;
    CHECK(t.says("attack Rat").empty());
    CHECK(t.npc->attack_cn == 0);

    far->y--;
    t.speaker_is(Companion::stranger);
    CHECK(t.says("attack Rat").empty());
    CHECK(t.npc->attack_cn == 0);
}

TEST_CASE("a companion's orders: it may be called by its name first, and the order may end in a mark")
{
    Companion t;
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 4, .y = ARENA_Y});

    t.speaker_is(Companion::master);
    for (const char *order : {"attack Rat", "Bob attack Rat", "bob, attack rat!", "Bob! Attack Rat."}) {
        INFO(order);
        t.npc->attack_cn = 0;
        CHECK(has(t.says(order), "Yes Ann, I will kill Rat!"));
        CHECK(t.npc->attack_cn == rat.nr());
    }
    t.npc->attack_cn = 0;
    CHECK(t.says("Bob attack").empty());
    CHECK(t.npc->attack_cn == 0);
}

TEST_CASE("a companion's orders: the one it is sent against learns who is behind it")
{
    Companion t;
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 4, .y = ARENA_Y});
    int enemies = 0;

    t.speaker_is(Companion::master);
    rat->any.group = 9;
    t.says("attack Rat");
    for (int k = 0; k < ENEMIES; k++) {
        enemies += (rat->npc_state.enemies[k] & 0xffff) == t.player.nr();
    }
    CHECK(enemies == 1);
}

TEST_CASE("a companion's orders: it attacks neither its master, nor itself, nor whom the gods protect; without a name "
          "nobody")
{
    Companion t;
    Character other = make_player({.name = "Dora", .x = ARENA_X + 4, .y = ARENA_Y});

    t.speaker_is(Companion::master);
    CHECK(has(t.says("attack Ann"), "But Ann, I would never attack you!"));
    CHECK(has(t.says("attack Bob"), "You want me to attack myself? That's silly, Ann!"));
    CHECK(t.says("attack Dora") ==
          "Bob: \"The Gods would be angry if we did that, you didn't want to anger the Gods, Ann did you?.\"\n");
    CHECK(t.says("attack").empty());
    CHECK(t.says("attack nobody").empty());
    CHECK(t.says("attack " + std::string(200, 'x')).empty());
    CHECK(t.npc->attack_cn == 0);

    t.player->kindred |= KIN_PURPLE;
    other->kindred |= KIN_PURPLE;
    CHECK(has(t.says("attack Dora"), "Yes Ann, I will kill Dora!"));
    CHECK(t.npc->attack_cn == other.nr());
}

TEST_CASE("a companion: quiet makes it silent, and talk again as much as its template does")
{
    Companion t;

    world.char_templates[CT_COMPANION].npc.talkative = 7;
    t.speaker_is(Companion::master);
    CHECK(has(t.says("quiet"), "Yes Ann, I will shut up now."));
    CHECK(t.npc->npc.talkative == 0);
    CHECK(has(t.says("quiet"), "Thank you, Ann, for letting me talk again!"));
    CHECK(t.npc->npc.talkative == 7);
}

TEST_CASE("a companion: its master, or a kindred it obeys, is answered even when it is not talkative")
{
    Companion t;

    for (auto s : {Companion::stranger, Companion::kindred, Companion::master}) {
        INFO("speaker ", (int)s);
        t.speaker_is(s);
        for (int talkative : {0, -19, -20}) {
            INFO("talkative ", talkative);
            t.npc->npc.talkative = talkative;
            CHECK(t.says("bye").empty() == (s == Companion::stranger || talkative == -20));
        }
    }
}

TEST_CASE("a companion: it tells its master, and nobody else, which spells it has and for how long")
{
    Companion t;

    t.speaker_is(Companion::kindred);
    CHECK(t.says("geronimo").empty());
    t.speaker_is(Companion::master);
    CHECK(has(t.says("geronimo"), "I have no spells on me at the moment."));

    for (auto [slot, name, ticks] : {std::tuple{0, "Bless", minutes(3) + seconds(7)}, {MAXSPELL - 1, "Light", 17}}) {
        Item spell = carry_item(t.npc, Carried::pack, 0, {.name = name});
        t.npc->item[0] = 0;
        t.npc->spell[slot] = (unsigned)spell.nr();
        spell->active = (unsigned)ticks;
    }
    CHECK(t.says("geronimo") == "Bob: \"Bless, for 3m 7s.\"\nBob: \"Light, for 0m 0s.\"\n");
}

TEST_CASE("a companion: on transfer it gives its master the experience it earned and dies, which costs a point of luck")
{
    Companion t;

    t.npc->npc_state.exp_earned = 41;
    t.player->luck = 10;
    t.player->points = t.player->points_tot = 100;
    t.speaker_is(Companion::kindred);
    CHECK(t.says("transfer").empty());
    CHECK(t.player->points == 100);

    t.speaker_is(Companion::master);
    const std::string answer = t.says("transfer");
    CHECK(has(answer, "I'd prefer to die in battle, Ann. But I shall obey my master."));
    CHECK(has(answer, "You get 41 experience points."));
    CHECK(t.player->points == 141);
    CHECK(t.player->points_tot == 141);
    CHECK(t.player->luck == 9);
    const bool alive = t.npc->used == USE_ACTIVE && !t.npc.is_body();
    CHECK_FALSE(alive);
    CHECK(effects_of(FX_GOODMAGIC) == 1);
}

/* ---- the guard at the Black Stronghold ---- */

namespace {

/* the guard who pays for what a player did in the Stronghold, and a player with points */
struct Guard : Chat {
    Guard()
    {
        npc->temp = CT_CANDLEGUARD;
        npc->npc.know_area = AREA_STRONGHOLD;
        define_item_template(IT_HEALPOTION, {.name = "Healing"});
        define_item_template(IT_MANAPOTION, {.name = "Mana"});
    }
    void has_points(int points)
    {
        player->player.bskills_at = points;
        player->player.bs_points = 0; /* spent */
    }
};

} // namespace

TEST_CASE("the Stronghold's guard: points are the kills by rank and the candles, less what was spent")
{
    Guard t;
    auto &p = t.player->player;

    t.player->points_tot = 0;
    CHECK(has(t.says("points?"), "You have 0 points."));
    p.bskills_below = 75; /* 25 of them make a point */
    CHECK(has(t.says("points?"), "You have 3 points."));
    p.bskills_below = 74;
    CHECK(has(t.says("points?"), "You have 2 points."));
    p.bskills_at = 10;
    CHECK(has(t.says("points?"), "You have 12 points."));
    p.bskills_above = 100;
    CHECK(has(t.says("points?"), "You have 212 points."));
    p.candles_returned = 2;
    CHECK(has(t.says("points?"), "You have 262 points."));
    p.bs_points = 60;
    CHECK(has(t.says("points?"), "You have 202 points."));
}

TEST_CASE("the Stronghold's guard: a point is worth more experience the more one has, from 1 to 125")
{
    Guard t;

    for (auto [total, exp] : {std::pair{0, 1},
                              {2 * 45123 - 1, 1},
                              {2 * 45123, 2},
                              {125 * 45123 - 1, 124},
                              {125 * 45123, 125},
                              {500 * 45123, 125}}) {
        INFO("experience ", total);
        t.player->points_tot = total;
        CHECK(has(t.says("points?"), "BUY EXPerience at " + std::to_string(exp) + " exp per point."));
    }
}

TEST_CASE("the Stronghold's guard: gold for points, a hundred at most at a time")
{
    Guard t;

    for (auto [points, sold] : {std::pair{1, 1}, {100, 100}, {101, 100}}) {
        INFO("points ", points);
        t.has_points(points);
        t.player->gold = 5;
        std::string answer;
        const std::string logs = logged([&] { answer = t.says("buy gold"); });
        CHECK(has(answer, "There you are, Ann. " + std::to_string(sold) + " gold coins."));
        CHECK(t.player->gold == 5 + sold * 100);
        CHECK(t.player->player.bs_points == sold);
        CHECK(has(logs, "bought gold from cityguard (" + std::to_string(sold) + " pts)"));
    }
    for (int points : {0, -3}) {
        INFO("points ", points);
        t.has_points(points);
        t.player->gold = 5;
        CHECK(has(t.says("buy gold"), "But you don't have any points to spend, Ann!"));
        CHECK(t.player->gold == 5);
        CHECK(t.player->player.bs_points == 0);
    }
}

TEST_CASE("the Stronghold's guard: a healing potion for 6 points, a mana potion for 9")
{
    Guard t;
    const struct {
        const char *words, *name, *item;
        int price;
    } rows[] = {{"buy health", "healing potion", "Healing", 6},
                {"buy healing", "healing potion", "Healing", 6},
                {"buy mana", "mana potion", "Mana", 9}};

    for (const auto &r : rows) {
        INFO(r.words);
        t.player->item[0] = 0;
        t.has_points(r.price - 1);
        CHECK(has(t.says(r.words), "But you don't have enough points to spend, Ann!"));
        CHECK(t.player->item[0] == 0);
        CHECK(t.player->player.bs_points == 0);

        t.has_points(r.price);
        CHECK(has(t.says(r.words), std::string("There you are, Ann. A ") + r.name + "."));
        CHECK(t.player->player.bs_points == r.price);
        REQUIRE(t.player->item[0] != 0);
        CHECK(std::string(Item(t.player->item[0])->name) == r.item);
        CHECK(Item(t.player->item[0])->carried == (unsigned)t.player.nr());
    }
}

TEST_CASE("the Stronghold's guard: with a full backpack there is no potion, and the points are kept")
{
    Guard t;

    for (int slot = 0; slot < MAXINV; slot++) {
        carry_item(t.player, Carried::pack, slot, {.name = "stone"});
    }
    t.has_points(20);
    CHECK(has(t.says("buy mana"), "But your backpack is full, Ann!"));
    CHECK(t.player->player.bs_points == 0);
    for (Item it : Item::all()) {
        const bool sold = it->used != USE_EMPTY && std::string(it->name) != "stone";

        CHECK_FALSE(sold);
    }
}

TEST_CASE("the Stronghold's guard: all points at once for experience, which can raise the rank")
{
    Guard t;

    t.has_points(0);
    CHECK(has(t.says("buy exp"), "But you don't have any points to spend, Ann!"));
    CHECK(t.player->points_tot == 0);
    t.has_points(1);
    CHECK(has(t.says("buy exp"), "You get 1 experience points."));

    t.player->points = 7;
    t.player->points_tot = 2 * 45123;
    t.player->player.rank_bonus = t.player.rank();
    t.has_points(300);
    std::string answer = t.says("buy exp");
    CHECK(has(answer, "You get 600 experience points."));
    CHECK_FALSE(has(answer, "You rose"));
    CHECK(t.player->points == 607);
    CHECK(t.player->points_tot == 2 * 45123 + 600);
    CHECK(t.player->player.bs_points == 300);

    t.player->points_tot = 0;
    t.player->player.rank_bonus = 0;
    REQUIRE(t.player.rank() == 0);
    t.has_points(5000);
    answer = t.says("buy exp");
    CHECK(has(answer, "You rose"));
    CHECK(t.player->player.rank_bonus == t.player.rank());
}

TEST_CASE("NPC chat: an NPC beside the speaker hears him; a dead one, whose body still lies there, does not")
{
    Chat t;
    auto say_near = [&] {
        game().map.area_say(t.player, t.player->x, t.player->y, "bye");
        return all_told(t.ear);
    };

    t.npc->skill[SK_PERCEPT][ST_BARE] = 50; /* it answers whom it sees */
    t.npc.recompute();
    CHECK(say_near() == "Ann: \"bye\"\nBob: \"Goodbye, Ann.\"\n");
    t.npc->flags |= CF_BODY;
    CHECK(say_near() == "Ann: \"bye\"\n");
}

TEST_CASE("areas: a place is told with every area it lies in, each with its own preposition or article")
{
    BlankWorld w;

    game().areas.list = {{100, 100, 110, 110, "Aston", 0},
                         {100, 100, 110, 110, "Temple", 1},
                         {100, 100, 110, 110, "Temple Street", 2},
                         {100, 100, 110, 110, "Gate", 3},
                         {106, 100, 110, 110, "Tavern", 1}};
    CHECK(game().areas.where(105, 105) == "in Aston, in the Temple, on Temple Street, at Gate");
    CHECK(game().areas.names_at(105, 105) == "Aston, Temple, Temple Street, Gate");

    game().areas.list = {{100, 200, 110, 210, "Aston", 0}}; /* both corners are inside */
    for (auto [x, y, inside] : {std::tuple{100, 200, true},
                                {110, 210, true},
                                {99, 205, false},
                                {111, 205, false},
                                {105, 199, false},
                                {105, 211, false}}) {
        INFO(x, ",", y);
        CHECK(game().areas.where(x, y) == (inside ? "in Aston" : ""));
        CHECK(game().areas.names_at(x, y) == (inside ? "Aston" : ""));
    }
}
