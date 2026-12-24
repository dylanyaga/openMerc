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
 * What comes out of a mouth: saying (game/characters/character_rules.cpp:
 * who hears it, the words with a meaning of their own, talking too fast,
 * under water, playing somebody else, swearing), shouting, an NPC's lines
 * with a sound in them, and asking when somebody was last seen
 * (game/characters/do.cpp).
 */
#include "testutil.h"

#include <crypt.h>
#include <stdlib.h>
#include <time.h>

#include <algorithm>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/numbers.h"
#include "app/app.h"
#include "app/game.h"

#include "command_speaker.h"

namespace {

/* Ann, who talks, and Bob beside her, who listens */
struct Talk {
    BlankWorld w;
    Speaker ann{{.name = "Ann"}}, bob{{.name = "Bob", .x = ARENA_X + 2}, MAXPLAYER - 2};
    std::string log; /* what the last words left in the server's log */

    /* the words, said at leisure; what Ann is told */
    std::string says(const std::string &text)
    {
        ann.c->player.say_count = 0;
        log = logged([&] {
            char buf[400];

            snprintf(buf, sizeof(buf), "%s", text.c_str());
            ann.c.say(buf);
        });
        return all_told(ann.ear);
    }
    std::string bob_hears()
    {
        return all_told(bob.ear);
    }
    /* whether she can say it like any other words */
    bool heard(const std::string &text)
    {
        const std::string line = "Ann: \"" + text + "\"\n";
        const bool ann_too = has(says(text), line);

        return has(bob_hears(), line) && ann_too;
    }
};

} // namespace

/* ---- saying ---- */

TEST_CASE("saying: it is heard by everybody around and the speaker, and what players say is logged")
{
    Talk t;
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 1, .y = ARENA_Y + 1});

    CHECK(t.says("hello there") == "Ann: \"hello there\"\n");
    CHECK(t.bob_hears() == "Ann: \"hello there\"\n");
    CHECK(has(t.log, "Says \"hello there\""));

    char squeak[] = "squeak";
    std::string log = logged([&] { rat.say(squeak); });
    CHECK(t.bob_hears() == "Rat: \"squeak\"\n");
    CHECK_FALSE(has(log, "Says"));
    rat->flags |= CF_USURP; /* somebody plays it: he talks like a player */
    log = logged([&] { rat.say(squeak); });
    CHECK(t.bob_hears() == "Rat: \"squeak\"\n");
    CHECK(has(log, "Says \"squeak\""));
}

TEST_CASE("saying: seven times at once at most, a second makes room for one more; notes to the log and NPCs are free")
{
    Talk t;
    auto once_more = [&](Character c, const char *text) {
        char buf[20];

        snprintf(buf, sizeof(buf), "%s", text);
        c.say(buf);
        all_told(t.ann.ear);
        return t.bob_hears();
    };

    for (int n = 0; n < MAXSAY / CNTSAY; n++) {
        INFO("time ", n);
        CHECK(once_more(t.ann.c, "hi") == "Ann: \"hi\"\n");
    }
    CHECK(once_more(t.ann.c, "hi").empty());
    t.ann.c->player.say_count = MAXSAY;
    char hi[] = "hi", note[] = "|hi";
    t.ann.c.say(hi);
    CHECK(all_told(t.ann.ear) == "Oops, you're a bit too fast for me!\n");
    CHECK(t.ann.c->player.say_count == MAXSAY + CNTSAY); /* the refused one counts too */
    CHECK(has(logged([&] { t.ann.c.say(note); }), "|hi"));
    CHECK(t.ann.c->player.say_count == MAXSAY + CNTSAY);

    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 1, .y = ARENA_Y + 1});
    for (int n = 0; n < 10; n++) {
        CHECK(once_more(rat, "hi") == "Rat: \"hi\"\n");
    }
}

TEST_CASE("saying: a note to the log is not heard, # and / begin a command, and help is told where to look")
{
    Talk t;

    CHECK(t.says("|a client's line").empty());
    CHECK(t.bob_hears().empty());
    CHECK(has(t.log, "|a client's line"));
    CHECK_FALSE(has(t.log, "Says"));
    for (const char *text : {"#afk", "/afk"}) {
        const std::string answer = t.says(text);
        CHECK(has(answer, t.ann.c->player.afk ? "Away." : "Back."));
        CHECK(t.bob_hears().empty());
        CHECK_FALSE(has(t.log, "Says"));
    }
    CHECK(t.says("help") == "Use #help instead.\nAnn: \"help\"\n");
    CHECK(t.bob_hears() == "Ann: \"help\"\n");
    CHECK(t.heard("help me"));
    CHECK_FALSE(has(t.says("help me"), "#help"));
}

TEST_CASE("saying: one who is shut up only croaks, but his commands and notes still work")
{
    Talk t;

    t.ann.c->flags |= CF_SHUTUP;
    CHECK(t.says("hello") == "You try to say something, but you only produce a croaking sound.\n");
    CHECK(t.bob_hears().empty());
    CHECK_FALSE(has(t.log, "Says"));
    CHECK(has(t.says("#afk"), "Away."));
    t.says("|note");
    CHECK(has(t.log, "|note"));
}

TEST_CASE("saying: the creator's password makes a god of the one who says it, if there is one")
{
    Talk t;
    const unsigned long long rights = CF_GREATERGOD | CF_GOD | CF_IMMORTAL | CF_CREATOR | CF_STAFF | CF_IMP;

    CHECK(t.heard("open sesame"));
    CHECK((t.ann.c->flags & rights) == 0u);

    write_file("server.conf", std::string("god_password_hash = ") + crypt("open sesame", "$1$salt$") + "\n");
    capture_stderr([] { REQUIRE(app().config.load("server.conf") == 0); });
    CHECK(t.heard("open sesam"));
    CHECK((t.ann.c->flags & rights) == 0u);
    CHECK(t.says("open sesame") == "Yes, Sire, I recognise you!\n");
    CHECK(t.bob_hears() == "openMerc RECOGNISES ITS CREATOR!\n");
    CHECK((t.ann.c->flags & rights) == rights);
    CHECK_FALSE(has(t.log, "sesame")); /* not a word of it in the log */
}

TEST_CASE("saying: a god's name fills what is below a fifth again, for luck, and only for his own followers")
{
    Talk t;
    Character c = t.ann.c;
    const int low = 99999, enough = 100000; /* of 500000 */

    c->hp[ST_TOTAL] = c->end[ST_TOTAL] = c->mana[ST_TOTAL] = 500;
    auto calls = [&](const char *name, bool purple, int luck, int hp, int end, int mana) {
        c->kindred = (c->kindred & ~KIN_PURPLE) | (purple ? KIN_PURPLE : 0u);
        c->luck = luck;
        c->a_hp = hp;
        c->a_end = end;
        c->a_mana = mana;
        srandom(3);
        CHECK(t.heard(name)); /* and he says it all the same */
        srandom(3);
    };
    auto gain = [] {
        return low + 50000 + (int)RANDOM(100000);
    };

    calls("Skua!", false, 101, low, enough, enough);
    CHECK(c->a_hp == gain());
    CHECK(c->luck == 101 - 25);
    calls("Skua!", false, 101, enough, low, enough);
    CHECK(c->a_end == gain());
    CHECK(c->luck == 101 - 10);
    calls("Skua!", false, 101, enough, enough, low);
    CHECK(c->a_mana == gain());
    CHECK(c->luck == 101 - 50);
    calls("Purple!", true, 200, low, low, low);
    CHECK(c->a_hp == gain());
    CHECK(c->a_end == gain());
    CHECK(c->a_mana == gain());
    CHECK(c->luck == 200 - 85);

    const struct {
        const char *what, *name;
        bool purple;
        int luck, left;
    } rows[] = {{"too little luck", "Skua!", false, 100, low}, {"enough left", "Skua!", false, 101, enough},
                {"another's god", "Skua!", true, 101, low},    {"another's god", "Purple!", false, 101, low},
                {"a small letter", "skua!", false, 101, low},  {"a word too much", "Skua! please", false, 101, low}};
    for (const auto &r : rows) {
        INFO(r.what, ": ", r.name);
        calls(r.name, r.purple, r.luck, r.left, r.left, r.left);
        CHECK(c->a_hp == r.left);
        CHECK(c->a_end == r.left);
        CHECK(c->a_mana == r.left);
        CHECK(c->luck == r.luck);
    }
    /* never beyond the size of the pool: with this much the smallest gain is too much */
    c->hp[ST_TOTAL] = c->end[ST_TOTAL] = c->mana[ST_TOTAL] = 40;
    calls("Skua!", false, 200, 7999, 7999, 7999);
    CHECK(c->a_hp == 40000);
    CHECK(c->a_end == 40000);
    CHECK(c->a_mana == 40000);
}

TEST_CASE("saying: under water it is only a blub, unless one can breathe there")
{
    Talk t;
    Character c = t.ann.c;

    Tile::at(c->x, c->y)->flags |= MF_UWATER;
    CHECK(t.says("hello") == "Ann: \"Blub!\"\n");
    CHECK(t.bob_hears() == "Ann: \"Blub!\"\n");
    CHECK(has(t.log, "Says \"hello\" Blub!"));
    Item spell = carry_item(c, Carried::pack, 0, {.name = "Green Pill"});
    c->item[0] = 0;
    for (int slot : {0, MAXSPELL - 1}) {
        INFO("spell ", slot);
        c->spell[slot] = (unsigned)spell.nr();
        spell->temp = IT_GREENPILL + 1;
        CHECK(t.says("hello") == "Ann: \"Blub!\"\n");
        spell->temp = IT_GREENPILL;
        CHECK(t.says("hello") == "Ann: \"hello\"\n");
        c->spell[slot] = 0;
    }
}

TEST_CASE("saying: words that look like somebody else's cost a slap from the gods, who may do it themselves")
{
    Talk t;
    const char slap[] = "A god reaches down and slaps you in the face.\n";
    const struct {
        const char *text;
        bool faked;
    } rows[] = {{"Bob: \"I am a fake", true},
                {"B: \"", true},
                {"so said Bob: \"hi\"", true}, /* anywhere in the line */
                {"Bob Bob: \"x", true},
                {"Bob:\"x", false}, /* no space */
                {"Bob:  \"x", false},
                {"Bob: x\"", false},
                {"Bob \"x", false},
                {"B2: \"x", false}, /* the name ends in a digit */
                {"2B: \"x", true},
                {": \"x", false},
                {"I b\"x", false},
                {"Bob: ", false},
                {"Bob", false}};

    for (const auto &r : rows) {
        INFO("saying ", r.text);
        t.ann.c->a_hp = 50000;
        CHECK(has(t.says(r.text), slap) == r.faked);
        CHECK(t.ann.c->a_hp == (r.faked ? 45000 : 50000));
        CHECK(has(t.log, "trying to fake") == r.faked);
        CHECK(has(t.bob_hears(), std::string("Ann: \"") + r.text));
    }
    t.ann.c->flags |= CF_GOD;
    CHECK_FALSE(has(t.says("Bob: \"hi"), slap));
    CHECK(has(t.log, "trying to fake")); /* noted all the same */
}

TEST_CASE("swearing: fifty seconds for each bad word; above eighty one is warned, above two minutes shut up")
{
    Talk t;
    Character c = t.ann.c;
    const char warning[] = "My, what a filthy mouth you have.", muted[] = "Now I'll shut your mouth for you!";

    write_file("badwords.txt", "zonk\n");
    game().names.load_words();
    CHECK(t.heard("nice weather"));
    CHECK(c->player.bad_words == 0);
    CHECK(t.says("you ZONK") == "Ann: \"you ZONK\"\n");
    CHECK(c->player.bad_words == seconds(50));

    const struct {
        int before;
        bool warned, shut;
    } rows[] = {{seconds(30), false, false},
                {seconds(30) + 1, true, false},
                {seconds(70), true, false},
                {seconds(70) + 1, false, true}};
    for (const auto &r : rows) {
        INFO("after ", r.before, " ticks of bad words");
        c->flags &= ~(unsigned long long)CF_SHUTUP;
        c->player.bad_words = r.before;
        const std::string answer = t.says("zonk");
        CHECK(has(answer, warning) == r.warned);
        CHECK(has(answer, muted) == r.shut);
        CHECK(c.has(CF_SHUTUP) == r.shut);
        CHECK(has(t.log, "Bad-Mouth warning for \"zonk\"") == r.warned);
        CHECK(has(t.log, "Auto-Shutup for \"zonk\"") == r.shut);
        CHECK(t.bob_hears().empty() == r.shut);
    }
    const int before = c->player.bad_words;
    t.says("zonk"); /* no more once he is quiet */
    CHECK(c->player.bad_words == before);

    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 1, .y = ARENA_Y + 1});
    char zonk[] = "zonk";
    for (int n = 0; n < 5; n++) { /* a monster may */
        rat.say(zonk);
    }
    CHECK_FALSE(rat.has(CF_SHUTUP));
    CHECK(has(t.bob_hears(), "Rat: \"zonk\""));
}

/* ---- shouting ---- */

TEST_CASE("shouting: every player there is hears it, and guards; not who is gone, does not want to or ignores one")
{
    Talk t;
    Character far = t.bob.c;
    auto shout = [&](const std::string &text) {
        t.ann.c->a_end = 50000;
        t.log = logged([&] {
            char buf[400];

            snprintf(buf, sizeof(buf), "%s", text.c_str());
            t.ann.c.shout(buf);
        });
        CHECK(t.ann.c->a_end == 0);
        all_told(t.ann.ear);
        return t.bob_hears();
    };

    Tile::at(far->x, far->y)->ch = 0;
    far->x = 20;
    CHECK(shout("hey") == "Ann shouts: \"hey\"\n");
    CHECK(has(t.log, "Shouts \"hey\""));
    CHECK(shout(std::string(250, 'a')) == "Ann shouts: \"" + std::string(200, 'a') + "\"\n");

    const struct {
        const char *what;
        void (*change)(Character bob, Character ann);
        bool hears, a_god_too;
    } rows[] = {{"nothing", [](Character, Character) {}, true, true},
                {"wants none", [](Character bob, Character) { bob->flags |= CF_NOSHOUT; }, false, true},
                {"ignores her", [](Character bob, Character ann) { bob->player.ignored[0] = ann.nr(); }, false, true},
                {"ignores all of her", [](Character bob, Character ann) { bob->player.hard_ignored[0] = ann.nr(); },
                 false, true},
                {"is gone", [](Character bob, Character) { bob->used = USE_NONACTIVE; }, false, false},
                {"is a monster", [](Character bob, Character) { bob->flags &= ~(unsigned long long)CF_PLAYER; }, false,
                 false},
                {"is a played monster",
                 [](Character bob, Character) {
                     bob->flags &= ~(unsigned long long)CF_PLAYER;
                     bob->flags |= CF_USURP;
                 },
                 true, true},
                {"is a guard",
                 [](Character bob, Character) {
                     bob->flags &= ~(unsigned long long)CF_PLAYER;
                     bob->temp = CT_LGUARD;
                 },
                 true, true}};
    const struct character bob = far.rec();
    for (const auto &r : rows) {
        INFO("row: ", r.what);
        r.change(far, t.ann.c);
        CHECK(shout("hey").empty() == !r.hears);
        t.ann.c->flags |= CF_GOD;
        CHECK(shout("hey").empty() == !r.a_god_too);
        t.ann.c->flags &= ~(unsigned long long)CF_GOD;
        far.rec() = bob;
    }

    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 1, .y = ARENA_Y + 1});
    char grr[] = "grr";
    rat->a_end = 50000;
    CHECK_FALSE(has(logged([&] { rat.shout(grr); }), "Shouts"));
    CHECK(t.bob_hears() == "Rat shouts: \"grr\"\n");
}

TEST_CASE("shouting: it takes fifty endurance, and who has less keeps it")
{
    Talk t;
    char hey[] = "hey";

    t.ann.c->a_end = 49999;
    t.ann.c.shout(hey);
    CHECK(all_told(t.ann.ear) == "You're too exhausted to shout!\n");
    CHECK(t.ann.c->a_end == 49999);
    CHECK(t.bob_hears().empty());
    t.ann.c->a_end = 60000;
    t.ann.c->flags |= CF_SHUTUP;
    t.ann.c.shout(hey);
    CHECK(t.ann.c->a_end == 60000); /* nothing for a croak */
    t.ann.c->flags &= ~(unsigned long long)CF_SHUTUP;
    t.ann.c.shout(nullptr);
    CHECK(t.ann.c->a_end == 60000);
    t.ann.c.shout(hey);
    CHECK(t.ann.c->a_end == 10000);
}

/* ---- an NPC's lines ---- */

TEST_CASE("a line of an NPC: #number# at its start is a sound for those around, and is not spoken")
{
    BlankWorld w;
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 1, .y = ARENA_Y + 1});
    Speaker bob({.name = "Bob", .x = ARENA_X + 2});
    const struct {
        const char *line, *spoken;
        int sound;
    } rows[] = {{"plain", "plain", 0},
                {"#12#Hello", "Hello", 12},
                {"#5Hi", "Hi", 5},
                {"##x", "x", 0},
                {"#0#zero", "zero", 0},
                {"#abc", "abc", 0},
                {"#3##double", "double", 3},
                {"#7", "", 7},
                {"", "", 0},
                {"x#12#y", "x#12#y", 0},
                {"# space", " space", 0},
                {"#12#4 of us", "4 of us", 12}};

    for (const auto &r : rows) {
        INFO("the line ", r.line);
        rat.speak("%s", r.line);
        std::string text;
        std::vector<int> sounds;
        for (const merc_Envelope &e : messages(bob.ear)) {
            if (e.which_body == merc_Envelope_log_tag) {
                text += e.body.log.text;
                CHECK(e.body.log.font == 1);
            } else if (e.which_body == merc_Envelope_play_sound_tag) {
                sounds.push_back((int)e.body.play_sound.sample);
            }
        }
        CHECK(text == std::string("Rat: \"") + r.spoken + "\"\n");
        CHECK(sounds == (r.sound ? std::vector<int>{r.sound} : std::vector<int>{}));
    }
    bob.c.speak("%s and %d", "one", 2); /* a player's is in the colour of talk */
    const std::vector<merc_Envelope> own = messages(bob.ear);
    REQUIRE(own.size() == 1);
    CHECK(std::string(own[0].body.log.text) == "Bob: \"one and 2\"\n");
    CHECK(own[0].body.log.font == 3);
}

/* ---- last seen ---- */

namespace {

/* the machine's clock in UTC for a test, whatever its zone */
struct InUtc {
    std::string old;
    bool had;

    InUtc() : had(getenv("TZ") != nullptr)
    {
        if (had) {
            old = getenv("TZ");
        }
        setenv("TZ", "UTC", 1);
        tzset();
    }
    ~InUtc()
    {
        if (had) {
            setenv("TZ", old.c_str(), 1);
        } else {
            unsetenv("TZ");
        }
        tzset();
    }
};

/* a time as the gods are told it */
std::string stamp(time_t t)
{
    char buf[40];

    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", gmtime(&t));
    return buf;
}

} // namespace

TEST_CASE("last seen: imps and gods are told the very second, and whether he is there now unless he is unseen")
{
    InUtc utc;
    Talk t;
    Character ann = t.ann.c, bob = t.bob.c;

    game().clock.set_mode(Clock::Mode::simulated);
    const time_t now = merc_time();
    bob->login_date = (now - 100000);
    bob->logout_date = (now - 3661);
    for (unsigned long long rank : {CF_IMP, CF_GOD}) {
        const std::string online = "PS: Bob is online right now!\n";
        const std::string line = "Bob was last seen on " + stamp(now - 3661) + " (time now: " + stamp(now) + ")\n";
        ann->flags = CF_PLAYER | rank;
        CHECK(t.ann.say("seen Bob") == line + online);
        CHECK(t.ann.say("seen " + num(bob)) == line + online);
        bob->flags |= CF_INVISIBLE;
        CHECK(t.ann.say("seen Bob") == line);
        bob->flags &= ~(unsigned long long)CF_INVISIBLE;
        bob->used = USE_NONACTIVE;
        CHECK(t.ann.say("seen Bob") == line);
        bob->used = USE_ACTIVE;
    }
    bob->login_date = (now - 60); /* came again since */
    CHECK(has(t.ann.say("seen Bob"), "last seen on " + stamp(now - 60) + " ("));
    bob->login_date = 4102444800; /* 2100-01-01: more seconds than 32 bits hold */
    CHECK(has(t.ann.say("seen Bob"), "last seen on 2100-01-01 00:00:00 ("));
}

TEST_CASE("last seen: a number names somebody only for imps, gods and played monsters; about a god only gods are told")
{
    Talk t;
    Character ann = t.ann.c, bob = t.bob.c;

    game().clock.set_mode(Clock::Mode::simulated);
    bob->login_date = merc_time();
    const struct {
        const char *what;
        unsigned long long flags;
        bool number, a_god;
    } rows[] = {{"player", CF_PLAYER, false, false},
                {"staff", CF_PLAYER | CF_STAFF, false, false},
                {"played monster", CF_USURP, true, false},
                {"imp", CF_PLAYER | CF_IMP, true, false},
                {"god", CF_PLAYER | CF_GOD, true, true}};
    for (const auto &r : rows) {
        INFO("row: ", r.what);
        ann->flags = r.flags;
        bob->flags &= ~(unsigned long long)CF_GOD;
        CHECK(has(t.ann.say("seen " + num(bob)), "Bob was last seen") == r.number);
        CHECK(has(t.ann.say("seen Bob"), "Bob was last seen"));
        bob->flags |= CF_GOD;
        CHECK(has(t.ann.say("seen Bob"), "Bob was last seen") == r.a_god);
    }
    ann->flags = CF_PLAYER;
    CHECK(has(t.ann.say("seen self"), "Ann was last seen"));
}
