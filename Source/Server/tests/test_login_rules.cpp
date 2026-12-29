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
 * Coming into the game and leaving it (game/session/login_flow.cpp): the
 * first message and the challenge, making a new character, logging in an old
 * one and why it is refused, the queue of a full server, what is left behind
 * when somebody goes. What each state does with an answer and a tick is in
 * test_login_steps.cpp, leaving by F12 and idling in test_client_commands.cpp.
 */
#include "testutil.h"

#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "Common/challenge.h"
#include "core/server.h"
#include "game/quests/quests.h"
#include "game/god/god.h"
#include "game/session/passwords.h"
#include "core/helper.h"
#include "core/numbers.h"
#include "core/entity.h"
#include "app/game.h"
#include "net/connection.h"
#include "game/items/item_data.h"
#include "game/session/login_flow.h"

#include "fixture.h"
#include "client_player.h"

namespace {

/* addresses as a socket gives them: the first three bytes are the net */
constexpr unsigned HOME = 0x0100007f, BANNED = 0x010010ac, BANNED_NET = 0x770010ac;
constexpr int HX = TEMPLE_OF_SKUA.x, HY = TEMPLE_OF_SKUA.y;

/* a client that connects: what it sends and what it is sent */
struct Guest {
    Connection &c;

    explicit Guest(int slot = MAXPLAYER - 1, unsigned address = HOME) : c(game().net.connection(slot))
    {
        if (!c.tbuf) {
            c.allocate();
        }
        c.sock = 0;
        REQUIRE(c.open(open("/dev/null", O_RDWR), address));
        c.unique = 0;
        c.lasttick = c.lasttick2 = globals()->ticker;
    }
    ~Guest()
    {
        if (c.sock) {
            close(c.sock);
            deflateEnd(&c.zs);
            c.sock = 0;
        }
        c.usnr = 0;
    }
    Guest(const Guest &) = delete;
    Guest &operator=(const Guest &) = delete;

    /* everything it was sent since the last call */
    std::vector<merc_Envelope> sent()
    {
        std::string bytes;
        std::vector<merc_Envelope> all;

        while (c.iptr != c.optr) { /* before it plays */
            unsigned char *data;
            const int len = c.pending(&data);
            bytes.append((const char *)data, (size_t)len);
            c.sent(len);
        }
        bytes.append((const char *)c.tbuf, (size_t)c.tptr); /* in the tick's frame */
        c.tptr = 0;
        for (int at = 0; at < (int)bytes.size();) {
            const unsigned char *p = (const unsigned char *)bytes.data() + at;
            const int size = envelope_frame_size(p, (int)bytes.size() - at);
            merc_Envelope e;
            REQUIRE(size > 0);
            REQUIRE(envelope_decode(p + ENVELOPE_HEADER, (size_t)(size - ENVELOPE_HEADER), e));
            all.push_back(e);
            at += size;
        }
        return all;
    }
    void hello(const merc_Hello &h)
    {
        run_envelope(c, ask(merc_Envelope_hello_tag, [&](auto &b) { b.hello = h; }));
    }
    void answer(bool right = true)
    {
        const unsigned value = xcrypt(c.challenge) ^ (right ? 0 : 1);
        run_envelope(c, ask(merc_Envelope_challenge_answer_tag, [&](auto &b) { b.challenge_answer.answer = value; }));
    }
    void step()
    {
        game().login.step(c);
    }
    /* the whole way in: hello, the right answer, the tick after it */
    void comes_in(const merc_Hello &h)
    {
        hello(h);
        answer();
        step();
    }
};

/* how the login ended, as the client was told; exactly one result is expected */
merc_LoginResult result(const std::vector<merc_Envelope> &all)
{
    merc_LoginResult r = merc_LoginResult_init_zero;
    int results = 0;

    for (const merc_Envelope &e : all) {
        if (e.which_body == merc_Envelope_login_result_tag) {
            r = e.body.login_result;
            results++;
        }
    }
    CHECK(results == 1);
    return r;
}

/* sent away, for this reason */
bool refused(Guest &g, int reason)
{
    const merc_LoginResult r = result(g.sent());

    CHECK((int)r.exit_reason == reason);
    return r.status == merc_LoginResult_Status_STATUS_REFUSED && (int)r.exit_reason == reason &&
           g.c.state == LoginState::exit;
}

std::string log_text_of(const std::vector<merc_Envelope> &all)
{
    std::string s;

    for (const merc_Envelope &e : all) {
        if (e.which_body == merc_Envelope_log_tag) {
            s += e.body.log.text;
        }
    }
    return s;
}

merc_Hello new_one(int race = CT_MERCENARY_M)
{
    merc_Hello h = merc_Hello_init_zero;

    h.protocol_version = merc_Protocol_PROTOCOL_VERSION;
    h.client_build = VERSION;
    h.new_character = true;
    h.race = (unsigned)race;
    return h;
}

merc_Hello old_one(Character ch)
{
    merc_Hello h = merc_Hello_init_zero;

    h.protocol_version = merc_Protocol_PROTOCOL_VERSION;
    h.client_build = VERSION;
    h.cn = (unsigned)ch.nr();
    h.pass1 = ch->pass1;
    h.pass2 = ch->pass2;
    return h;
}

void with_password(merc_Hello &h, const char *password)
{
    snprintf(h.password, sizeof(h.password), "%s", password);
}

/* a player who is not in the game; his temple is at 600, 600 and his tavern at 700, 700 */
Character sleeper(const CharSpec &spec = {})
{
    Character ch = make_player(spec);

    game().map.remove(ch);
    ch->x = ch->y = 0;
    ch->used = USE_NONACTIVE;
    ch->pass1 = 1111;
    ch->pass2 = 2222;
    ch->temple_x = ch->temple_y = 600;
    ch->tavern_x = ch->tavern_y = 700;
    return ch;
}

/* the templates new characters are made from */
struct Lobby {
    BlankWorld w;

    Lobby()
    {
        for (int temp : {CT_MERCENARY_M, CT_TEMPLAR_M, CT_HARAKIM_M, CT_MERCENARY_F, CT_TEMPLAR_F, CT_HARAKIM_F}) {
            define_char_template(temp, {.name = "Race"});
        }
        globals()->ticker = 100000;
        game().clock.set_mode(Clock::Mode::simulated); /* the dates can be compared */
    }
};

/* nobody can be put on the 25 tiles around x, y, though the way across them is free */
void crowd(int x, int y)
{
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            Tile::at(x + dx, y + dy)->to_ch = 4711;
        }
    }
}

} // namespace

/* ---- the first messages ---- */

TEST_CASE("logging in: the first message is answered with a challenge and the message of the day")
{
    Lobby w;
    Character ch = sleeper();

    write_file("mod.txt", "Be nice.");
    game().motd.load();
    for (bool fresh : {true, false}) {
        INFO("new character ", fresh);
        Guest g;
        g.hello(fresh ? new_one(77) : old_one(ch));
        std::vector<merc_Envelope> all = g.sent();
        REQUIRE(all.size() == 1);
        REQUIRE(all[0].which_body == merc_Envelope_challenge_tag);
        CHECK(all[0].body.challenge.challenge == g.c.challenge);
        CHECK(g.c.challenge != 0);
        CHECK(has(all[0].body.challenge.motd, "Be nice."));
        CHECK(g.c.state == (fresh ? LoginState::new_challenge : LoginState::login_challenge));
        CHECK(g.c.race == (fresh ? 77 : 0));
        CHECK(g.c.usnr == (fresh ? 0u : (unsigned)ch.nr()));
        CHECK(g.c.pass1 == (fresh ? 0u : 1111u));
        CHECK(g.c.pass2 == (fresh ? 0u : 2222u));
    }
}

TEST_CASE("logging in: another protocol version is sent away at once")
{
    Lobby w;
    Guest g;
    merc_Hello h = new_one();

    h.protocol_version++;
    g.hello(h);
    CHECK(refused(g, LO_VERSION));
}

TEST_CASE("logging in: a client keeps its unique number, and gets the next one when it has none")
{
    Lobby w;

    globals()->unique = 41;
    for (auto [brought, gets] : {std::pair{0x55ull, 0x55ull}, {0ull, 42ull}, {0ull, 43ull}}) {
        Guest g;
        merc_Hello h = new_one();
        h.unique_id = brought;
        g.comes_in(h);
        CHECK(g.c.unique == gets);
        CHECK(result(g.sent()).unique_id == gets);
    }
    CHECK(globals()->unique == 43);
}

TEST_CASE("logging in: a character number that cannot be, or a wrong answer to the challenge, ends it")
{
    Lobby w;
    Character ch = sleeper();

    for (int cn : {0, -1, MAXCHARS}) {
        INFO("number ", cn);
        Guest g;
        merc_Hello h = old_one(ch);
        h.cn = (unsigned)cn;
        g.hello(h);
        CHECK(refused(g, LO_CHALLENGE));
    }
    for (bool fresh : {true, false}) {
        INFO("new character ", fresh);
        Guest g;
        g.hello(fresh ? new_one() : old_one(ch));
        g.sent();
        g.answer(false);
        CHECK(refused(g, LO_CHALLENGE));
        CHECK(ch->used == USE_NONACTIVE);
    }
}

TEST_CASE("logging in: bytes that are no message log the client out")
{
    Lobby w;
    Guest g;
    unsigned char junk[] = {0xff, 0xff, 0xff, 0xff};

    game().client_commands.run_message(g.c, junk, sizeof(junk));
    CHECK(refused(g, LO_PARAMS));
}

TEST_CASE("logging in: messages may arrive in pieces; a client that sends anything else is logged out")
{
    Lobby w;
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    const size_t n = envelope_encode(ask(merc_Envelope_hello_tag, [](auto &b) { b.hello = new_one(); }), CL_PROTO, buf,
                                     sizeof(buf));
    REQUIRE(n > 6);

    {
        Guest g;
        memcpy(g.c.inbuf, buf, 5);
        g.c.in_len = 5;
        game().client_commands.read_input(g.c);
        CHECK(g.c.in_len == 5);
        CHECK(g.c.state == LoginState::connect);
        memcpy(g.c.inbuf + 5, buf + 5, n - 5);
        g.c.in_len = (int)n;
        game().client_commands.read_input(g.c);
        CHECK(g.c.in_len == 0);
        CHECK(g.c.state == LoginState::new_challenge);
    }
    for (bool too_long : {false, true}) { /* a length no message can have; the 16 bytes an old client would send */
        INFO("too long ", too_long);
        Guest g;
        memset(g.c.inbuf, 0, 16);
        g.c.inbuf[0] = too_long ? CL_PROTO : CL_PROTO + 1;
        put_u16(g.c.inbuf + 1, 60000);
        g.c.in_len = too_long ? 3 : 16;
        game().client_commands.read_input(g.c);
        CHECK(g.c.in_len == 0);
        CHECK(refused(g, LO_PARAMS));
    }
}

/* ---- a new character ---- */

TEST_CASE("a new character: it is made from the race's template, stands at home and its keys go to the client")
{
    const struct {
        int race, temp;
    } rows[] = {{CT_MERCENARY_M, CT_MERCENARY_M},
                {CT_TEMPLAR_M, CT_TEMPLAR_M},
                {CT_HARAKIM_M, CT_HARAKIM_M},
                {CT_MERCENARY_F, CT_MERCENARY_F},
                {CT_TEMPLAR_F, CT_TEMPLAR_F},
                {CT_HARAKIM_F, CT_HARAKIM_F},
                {5, CT_MERCENARY_M},
                {0, CT_MERCENARY_M},
                {MAXTCHARS + 7, CT_MERCENARY_M}};

    for (const auto &r : rows) {
        INFO("race ", r.race);
        Lobby w;
        ClientPlayer other({.name = "Other"}, MAXPLAYER - 2);
        Guest g;

        g.comes_in(new_one(r.race));
        const std::vector<merc_Envelope> all = g.sent();
        const merc_LoginResult told = result(all);
        Character ch((int)g.c.usnr);
        REQUIRE(ch);
        CHECK(told.status == merc_LoginResult_Status_STATUS_NEW_CHARACTER);
        CHECK(told.cn == (unsigned)ch.nr());
        CHECK(told.pass1 == ch->pass1);
        CHECK(told.pass2 == ch->pass2);
        CHECK(told.server_version == VERSION);
        CHECK(ch->temp == r.temp);
        CHECK(ch->used == USE_ACTIVE);
        CHECK(ch.is_player());
        CHECK(ch.has(CF_NEWUSER));
        CHECK(ch->x == HX);
        CHECK(ch->y == HY);
        CHECK(ch->temple_x == HX);
        CHECK(ch->temple_y == HY);
        CHECK(ch->tavern_x == HX);
        CHECK(ch->tavern_y == HY);
        CHECK(ch->points == 0);
        CHECK(ch->points_tot == 0);
        CHECK(ch->luck == 205);
        CHECK(ch->mode == 1);
        CHECK(ch->creation_date == merc_time());
        CHECK(ch->login_date == merc_time());
        CHECK(ch->addr == HOME);
        CHECK(ch->player.login_nets[0] == HOME);
        CHECK(ch->connection == g.c.nr());
        CHECK(g.c.pass1 == ch->pass1);
        CHECK(g.c.pass2 == ch->pass2);
        CHECK(g.c.state == LoginState::normal);
        CHECK(g.c.ltick == 0);
        CHECK(g.c.ticker_started == 1);
        CHECK(has(log_text_of(all), "Welcome to openMerc"));
        CHECK_FALSE(has(log_text_of(all), "password"));
        CHECK_FALSE(ch.has(CF_PASSWD));
        CHECK(all_told(other.ear) == "A new player has entered the game.\n");
    }
}

TEST_CASE("a new character: the quests of whoever had its number before are not its own")
{
    Lobby w;
    int next = 1; /* the number it will get: the lowest free one */
    Guest g;

    while (Character(next)->used) {
        next++;
    }
    game().quests->log.entry(Character(next), 7).times_done = 2;
    const Item tail = make_item({.name = "tail", .driver = IDR_QUESTITEM, .x = HX + 5, .y = HY});

    QuestItemData(tail).set_owner(next);
    g.comes_in(new_one(CT_MERCENARY_M));
    REQUIRE((int)g.c.usnr == next);
    CHECK(game().quests->log.find(Character(next), 7) == nullptr);
    CHECK(tail->used == USE_EMPTY); /* nor what he was to bring */
}

TEST_CASE("a new character: with home crowded it stands beside it; with no room there, it is not made")
{
    const struct {
        int crowds; /* how many of the five places are taken */
        int x, y;
    } rows[] = {{0, HX, HY}, {1, HX + 3, HY}, {2, HX - 3, HY}, {3, HX, HY + 3}, {4, HX, HY - 3}, {5, 0, 0}};

    for (const auto &r : rows) {
        INFO("taken ", r.crowds);
        Lobby w;
        Guest g;
        define_item_template(IT_CLOTH_ARMOR, {.name = "coat"});
        CharTemplate(CT_MERCENARY_M)->worn[WN_BODY] = IT_CLOTH_ARMOR;
        const int places[][2] = {{HX, HY}, {HX + 3, HY}, {HX - 3, HY}, {HX, HY + 3}, {HX, HY - 3}};
        int players = 0;

        for (int k = 0; k < r.crowds; k++) {
            crowd(places[k][0], places[k][1]);
        }
        g.comes_in(new_one());
        for (Character ch : Character::all()) {
            players++;
            CHECK(abs(ch->x - r.x) <= 2);
            CHECK(abs(ch->y - r.y) <= 2);
        }
        CHECK(players == (r.crowds < 5));
        if (r.crowds == 5) {
            CHECK(refused(g, LO_NOROOM));
            for (Item it : Item::all()) { /* nor its things */
                CHECK(it->carried == 0u);
            }
        } else {
            CHECK(g.c.state == LoginState::normal);
        }
    }
}

TEST_CASE("a new character: a password given with the first message becomes its own")
{
    Lobby w;
    Guest g;
    merc_Hello h = new_one();

    with_password(h, "secret");
    g.comes_in(h);
    Character ch((int)g.c.usnr);
    CHECK(ch.has(CF_PASSWD));
    CHECK(password_fits("secret", ch->passwd_hash));
    CHECK(has(log_text_of(g.sent()), "Set your password."));
}

/* ---- an old character ---- */

TEST_CASE("an old character: it wakes in its tavern, which is its temple from then on")
{
    Lobby w;
    ClientPlayer other({.name = "Other"}, MAXPLAYER - 2);
    Character ch = sleeper({.name = "Ann", .x = ARENA_X + 3, .y = ARENA_Y});
    Guest g;

    ch->current_online_time = 99;
    g.comes_in(old_one(ch));
    const std::vector<merc_Envelope> all = g.sent();
    const merc_LoginResult told = result(all);
    CHECK(told.status == merc_LoginResult_Status_STATUS_OK);
    CHECK(told.cn == (unsigned)ch.nr());
    CHECK(told.server_version == VERSION);
    CHECK(ch->used == USE_ACTIVE);
    CHECK(ch->x == 700);
    CHECK(ch->y == 700);
    CHECK(Tile::at(700, 700)->ch == (unsigned)ch.nr());
    CHECK(ch->tavern_x == 600);
    CHECK(ch->tavern_y == 600);
    CHECK(ch->connection == g.c.nr());
    CHECK(ch->login_date == merc_time());
    CHECK(ch->addr == HOME);
    CHECK(ch->player.login_nets[0] == HOME);
    CHECK(ch->current_online_time == 0);
    CHECK_FALSE(ch.has(CF_INVISIBLE));
    CHECK(g.c.state == LoginState::normal);
    CHECK(g.c.ltick == 0);
    CHECK(g.c.ticker_started == 1);
    CHECK(g.c.cpl.mode == -1); /* the client is told the pace whatever it is */
    CHECK(has(log_text_of(all), "Welcome to openMerc"));
    CHECK_FALSE(has(log_text_of(all), "invisible"));
    CHECK(all_told(other.ear) == "Ann entered the game.\n");
}

TEST_CASE("an old character: with the tavern crowded it wakes beside it; with no room there, it stays out")
{
    const struct {
        int crowds, x, y;
    } rows[] = {{0, 700, 700}, {1, 703, 700}, {2, 697, 700}, {3, 700, 703}, {4, 700, 697}, {5, 0, 0}};

    for (const auto &r : rows) {
        INFO("taken ", r.crowds);
        Lobby w;
        Character ch = sleeper();
        Guest g;
        const int places[][2] = {{700, 700}, {703, 700}, {697, 700}, {700, 703}, {700, 697}};

        for (int k = 0; k < r.crowds; k++) {
            crowd(places[k][0], places[k][1]);
        }
        g.hello(old_one(ch));
        g.answer();
        g.step();
        CHECK(abs(ch->x - r.x) <= 2);
        CHECK(abs(ch->y - r.y) <= 2);
        CHECK(ch->used == (r.crowds < 5 ? USE_ACTIVE : USE_NONACTIVE));
        CHECK(g.c.state == (r.crowds < 5 ? LoginState::normal : LoginState::exit));
    }
}

TEST_CASE("an old character: who may not come in, and what the client is told")
{
    struct Row {
        const char *name;
        int reason; /* 0: comes in */
        void (*make)(Character ch, merc_Hello &h);
    };
    const Row rows[] = {
            {"the right keys", 0, [](Character, merc_Hello &) {}},
            {"a wrong first key", LO_PASSWORD, [](Character, merc_Hello &h) { h.pass1++; }},
            {"a wrong second key", LO_PASSWORD, [](Character, merc_Hello &h) { h.pass2++; }},
            {"a password that is not asked for", 0, [](Character, merc_Hello &h) { with_password(h, "secret"); }},
            {"the right password", 0,
             [](Character ch, merc_Hello &h) {
                 ch->flags |= CF_PASSWD;
                 copy_text(ch->passwd_hash, hash_password("secret").c_str());
                 with_password(h, "secret");
             }},
            {"a wrong password", LO_PASSWORD,
             [](Character ch, merc_Hello &h) {
                 ch->flags |= CF_PASSWD;
                 copy_text(ch->passwd_hash, hash_password("secret").c_str());
                 with_password(h, "secre");
             }},
            {"no password", LO_PASSWORD,
             [](Character ch, merc_Hello &) {
                 ch->flags |= CF_PASSWD;
                 copy_text(ch->passwd_hash, hash_password("secret").c_str());
             }},
            {"a deleted character", LO_PASSWORD, [](Character ch, merc_Hello &) { ch->used = USE_EMPTY; }},
            {"an NPC", LO_PASSWORD, [](Character ch, merc_Hello &) { ch->flags &= ~(unsigned long long)CF_PLAYER; }},
            {"one that was kicked", LO_KICKED, [](Character ch, merc_Hello &) { ch->flags |= CF_KICKED; }},
    };

    for (const Row &r : rows) {
        INFO("row: ", r.name);
        Lobby w;
        Character ch = sleeper();
        Guest g;
        merc_Hello h = old_one(ch);

        r.make(ch, h);
        const int used = ch->used;
        g.hello(h);
        g.answer();
        g.sent();
        g.step();
        if (r.reason) {
            CHECK(refused(g, r.reason));
            CHECK(ch->used == used);
            CHECK(ch->connection == 0);
            CHECK(ch->x == 0);
        } else {
            CHECK(result(g.sent()).status == merc_LoginResult_Status_STATUS_OK);
            CHECK(g.c.state == LoginState::normal);
        }
    }
}

TEST_CASE("logging in: a client that is too old, or whose number got lost, is sent away")
{
    Lobby w;
    Character ch = sleeper();

    for (LoginState state : {LoginState::newlogin, LoginState::login}) {
        INFO("state ", (int)state);
        Guest g;
        g.c.state = state;
        g.c.usnr = (unsigned)ch.nr();
        g.c.pass1 = ch->pass1;
        g.c.version = MINVERSION - 1;
        g.step();
        CHECK(refused(g, LO_VERSION));
    }
    for (unsigned cn : {0u, (unsigned)MAXCHARS}) {
        Guest g;
        g.c.state = LoginState::login;
        g.c.version = VERSION;
        g.c.usnr = cn;
        g.step();
        CHECK(refused(g, LO_PARAMS));
    }
}

TEST_CASE("logging in: a banned net is sent away, but the golden list and the gods come in from anywhere")
{
    for (unsigned address : {HOME, BANNED, BANNED_NET}) {
        const bool banned = address != HOME;
        INFO("address ", address);
        {
            Lobby w;
            game().bans.add("test", "somebody", BANNED);
            Guest g(MAXPLAYER - 1, address);
            g.hello(new_one());
            g.answer();
            g.sent();
            g.step();
            CHECK((g.c.state == LoginState::normal) == !banned);
            if (banned) {
                CHECK(refused(g, LO_KICKED));
            }
        }
        for (unsigned long long flag : {0ull, (unsigned long long)CF_GOLDEN, (unsigned long long)CF_GOD}) {
            INFO("flag ", flag);
            Lobby w;
            game().bans.add("test", "somebody", BANNED);
            Character ch = sleeper();
            Guest g(MAXPLAYER - 1, address);
            ch->flags |= flag;
            g.hello(old_one(ch));
            g.answer();
            g.sent();
            g.step();
            CHECK((g.c.state == LoginState::normal) == (!banned || flag));
            if (banned && !flag) {
                CHECK(refused(g, LO_KICKED));
            }
        }
    }
}

TEST_CASE("an old character: one that is playing already is taken over, and the client before is sent away")
{
    Lobby w;
    Character ch = sleeper();
    Guest first(MAXPLAYER - 2), second;

    first.comes_in(old_one(ch));
    first.sent();
    REQUIRE(ch->connection == first.c.nr());
    second.comes_in(old_one(ch));
    CHECK(refused(first, LO_IDLE));
    CHECK(result(second.sent()).status == merc_LoginResult_Status_STATUS_OK);
    CHECK(second.c.state == LoginState::normal);
    CHECK(ch->used == USE_ACTIVE);
    CHECK(ch->connection == second.c.nr());
}

TEST_CASE("an old character: a god comes in invisible, and is reminded of it")
{
    Lobby w;
    Character ch = sleeper({.name = "Zeus", .flags = CF_GOD});
    Guest g;

    g.comes_in(old_one(ch));
    CHECK(ch.has(CF_INVISIBLE));
    CHECK(has(log_text_of(g.sent()), "Remember, you are invisible!"));
}

TEST_CASE("an old character: the body of an imp who plays a monster stays where it is")
{
    Lobby w;
    Character ch = sleeper({.name = "Zeus", .flags = CF_GOD | CF_CCP});
    Guest g;

    ch->used = USE_ACTIVE;
    ch->x = ch->y = 650;
    g.comes_in(old_one(ch));
    CHECK(g.c.state == LoginState::normal);
    CHECK(ch->x == 650);
    CHECK_FALSE(ch.has(CF_INVISIBLE));
    CHECK_FALSE(has(log_text_of(g.sent()), "invisible"));
}

TEST_CASE("an old character: a recall under way is taken from it, other spells stay")
{
    Lobby w;
    Character ch = sleeper();
    Guest g;

    for (int slot : {0, MAXSPELL - 1}) {
        Item it = carry_item(ch, Carried::pack, 0, {.name = "Recall"});
        it->temp = SK_RECALL;
        ch->spell[slot] = (unsigned)it.nr();
    }
    Item bless = carry_item(ch, Carried::pack, 0, {.name = "Bless"});
    bless->temp = SK_BLESS;
    ch->spell[5] = (unsigned)bless.nr();
    ch->item[0] = 0;
    CHECK(has(logged([&] { g.comes_in(old_one(ch)); }), "CHEATER: removed active teleport"));
    CHECK(ch->spell[0] == 0);
    CHECK(ch->spell[MAXSPELL - 1] == 0);
    CHECK(ch->spell[5] == (unsigned)bless.nr());
}

TEST_CASE("an old character: a password given with the first message becomes its own, if it has none")
{
    Lobby w;
    Character ch = sleeper();
    Guest g;
    merc_Hello h = old_one(ch);

    with_password(h, "secret");
    g.comes_in(h);
    CHECK(ch.has(CF_PASSWD));
    CHECK(password_fits("secret", ch->passwd_hash));
}

TEST_CASE("an old character: who became a Seyan'Du keeps the password they had")
{
    Lobby w;
    Character ch = sleeper();

    define_char_template(CT_SEYANDU_M, {.name = "Seyan'Du"});
    ch->flags |= CF_PASSWD;
    copy_text(ch->passwd_hash, hash_password("secret").c_str());
    god_racechange(ch, CT_SEYANDU_M);
    ch->used = USE_NONACTIVE;
    for (bool right : {false, true}) {
        INFO("the right password ", right);
        Guest g;
        merc_Hello h = old_one(ch);

        with_password(h, right ? "secret" : "");
        g.hello(h);
        g.answer();
        g.sent();
        g.step();
        CHECK((g.c.state == LoginState::normal) == right);
    }
}

TEST_CASE("becoming a Seyan'Du: home is the temple of Skua, or the Purple One's for one who is his")
{
    for (bool purple : {false, true}) {
        INFO("of the Purple One ", purple);
        BlankWorld w;
        Character ch = make_player({.kindred = KIN_MERCENARY | KIN_MALE | (purple ? KIN_PURPLE : 0)});
        const Place home = purple ? TEMPLE_OF_THE_PURPLE_ONE : TEMPLE_OF_SKUA;

        define_char_template(CT_SEYANDU_M, {.name = "Seyan'Du", .kindred = KIN_SEYAN_DU | KIN_MALE});
        god_racechange(ch, CT_SEYANDU_M);
        CHECK(ch->kindred == (KIN_SEYAN_DU | KIN_MALE | (purple ? KIN_PURPLE : 0)));
        CHECK(ch->temple_x == home.x);
        CHECK(ch->temple_y == home.y);
    }
}

TEST_CASE("passwords: a hash has a salt of its own, and no hash fits nothing")
{
    BlankWorld w;
    const std::string first = hash_password("secret"), second = hash_password("secret");

    CHECK(first != second);
    CHECK(first.size() < sizeof(Character(1)->passwd_hash));
    CHECK(password_fits("secret", first.c_str()));
    CHECK(password_fits("secret", second.c_str()));
    CHECK_FALSE(password_fits("Secret", first.c_str()));
    CHECK_FALSE(password_fits("", ""));
    CHECK_FALSE(password_fits("secret", "secret"));
}

TEST_CASE("the nets a player came from: each once, the latest first, ten at most")
{
    BlankWorld w;
    Character ch = make_player({});
    auto nets = [&] {
        std::vector<unsigned> v;
        for (int n = 0; n < LOGIN_NETS; n++) {
            v.push_back(ch->player.login_nets[n]);
        }
        return v;
    };

    for (unsigned net = 1; net <= 11; net++) {
        ch.as_player().add_net(net);
    }
    CHECK(nets() == std::vector<unsigned>{11, 10, 9, 8, 7, 6, 5, 4, 3, 2});
    ch.as_player().add_net(0x22000009); /* the fourth byte is the machine, not the net */
    CHECK(nets() == std::vector<unsigned>{0x22000009, 11, 10, 8, 7, 6, 5, 4, 3, 2});
    ch.as_player().add_net(0x22000009);
    CHECK(nets() == std::vector<unsigned>{0x22000009, 11, 10, 8, 7, 6, 5, 4, 3, 2});
}

/* ---- the full server ---- */

namespace {

/* the client of ch (none: of a new character) tries to come in: its place in the queue, 0 when it comes in (it goes
   out again) */
int tries(Guest &g, Character ch)
{
    g.c.state = ch ? LoginState::login : LoginState::newlogin;
    g.c.version = VERSION;
    g.c.race = CT_MERCENARY_M;
    g.c.usnr = (unsigned)ch.nr();
    g.c.pass1 = ch ? ch->pass1 : 0;
    g.c.pass2 = ch ? ch->pass2 : 0;
    g.sent();
    g.step();
    if (g.c.state == LoginState::normal) {
        game().login.log_out(Character((int)g.c.usnr), 0, LO_TAVERN);
        g.sent();
        return 0;
    }
    const merc_LoginResult told = result(g.sent());
    CHECK(told.status == merc_LoginResult_Status_STATUS_QUEUED);
    CHECK((int)told.queue_priority == g.c.prio);
    return (int)told.queue_place;
}

} // namespace

TEST_CASE("the queue: the limit is set and removed, and whoever does it is told")
{
    BlankWorld w;
    ClientPlayer god({.flags = CF_GOD});

    game().login.set_limit(god.c, 30);
    CHECK(all_told(god.ear) == "Enabled cap, setting to 30\n");
    CHECK((globals()->flags & GF_CAP) != 0);
    CHECK(globals()->cap == 30);
    game().login.set_limit(god.c, 0);
    CHECK(all_told(god.ear) == "Removed cap, old setting was at 30\n");
    CHECK((globals()->flags & GF_CAP) == 0);
}

TEST_CASE("the queue: each try raises a client's priority by ten, more for imps, staff and the golden list, less for "
          "the black")
{
    const struct {
        unsigned long long flags;
        int prio;
    } rows[] = {{0, 10},         {CF_IMP, 35},  {CF_STAFF, 20},
                {CF_GOLDEN, 20}, {CF_BLACK, 5}, {CF_IMP | CF_STAFF | CF_GOLDEN, 55}};

    for (const auto &r : rows) {
        INFO("flags ", r.flags);
        Lobby w;
        Character ch = sleeper();
        Guest g;

        ch->flags |= r.flags;
        globals()->players_online = 1;
        game().login.set_limit(Character(), 1);
        CHECK(tries(g, ch) == 1);
        CHECK(g.c.prio == r.prio);
        CHECK(tries(g, ch) == 1);
        CHECK(g.c.prio == 2 * r.prio);
    }
    Lobby w;
    Guest g;
    globals()->players_online = 1;
    game().login.set_limit(Character(), 1);
    CHECK(tries(g, Character()) == 1); /* a new character */
    CHECK(g.c.prio == 10);
}

TEST_CASE("the queue: nobody waits without a limit, a god never, nor one whose body lies somewhere")
{
    Lobby w;
    Character ch = sleeper(), other = make_player({.name = "Other", .x = ARENA_X + 4, .y = ARENA_Y});
    Character body = make_npc({.name = "Body", .x = ARENA_X + 6, .y = ARENA_Y});
    Guest g;

    globals()->players_online = 5;
    CHECK(tries(g, ch) == 0);
    game().login.set_limit(Character(), 1);
    CHECK(tries(g, ch) == 1);

    body->flags = CF_BODY;
    body->corpse.owner = other.nr();
    CHECK(tries(g, ch) == 1);
    body->corpse.owner = ch.nr();
    CHECK(tries(g, ch) == 0);
    body->corpse.owner = 0;
    ch->flags |= CF_GOD;
    CHECK(tries(g, ch) == 0);
}

TEST_CASE("the queue: the place is behind those who wait with as much priority or more; it comes in when there is room "
          "for that many")
{
    Lobby w;
    Guest g(1), more(2), same(3), less(4), plays(5), leaves(MAXPLAYER - 1);
    auto set = [](Guest &o, LoginState s, int prio) {
        o.c.state = s;
        o.c.prio = prio;
    };

    set(more, LoginState::cap, 30);
    set(same, LoginState::newcap, 20);
    set(less, LoginState::cap, 19);
    set(plays, LoginState::normal, 90);
    set(leaves, LoginState::exit, 90);
    globals()->players_online = 7;
    auto place = [&](int limit) {
        g.c.prio = 10; /* twenty with this try */
        game().login.set_limit(Character(), limit);
        return tries(g, Character());
    };
    CHECK(place(9) == 3);
    CHECK(globals()->queuesize == 3 + 7 - 9); /* three wait besides it */
    CHECK(place(10) == 0);
    CHECK(place(1) == 3);
    set(leaves, LoginState::connect, 20);
    CHECK(place(10) == 4);
}

TEST_CASE(
        "the queue: the client is told its place and priority, tries again after ten seconds and comes in when it can")
{
    Lobby w;
    Character ch = sleeper();

    for (bool fresh : {true, false}) {
        INFO("new character ", fresh);
        Guest g;
        globals()->players_online = 1;
        game().login.set_limit(Character(), 1);
        g.hello(fresh ? new_one() : old_one(ch));
        g.answer();
        g.sent();
        g.c.lasttick2 = 0;
        for (int round = 1; round <= 2; round++) {
            INFO("try ", round);
            g.step();
            const merc_LoginResult told = result(g.sent());
            CHECK(told.status == merc_LoginResult_Status_STATUS_QUEUED);
            CHECK(told.queue_place == 1);
            CHECK(told.queue_priority == (unsigned)(10 * round));
            CHECK(g.c.state == (fresh ? LoginState::newcap : LoginState::cap));
            CHECK(g.c.lasttick == globals()->ticker);
            CHECK(g.c.lasttick2 == globals()->ticker); /* it is not idling */
            globals()->ticker += seconds(10) + 1;
            g.step(); /* the wait is over */
            CHECK(g.sent().empty());
        }
        game().login.set_limit(Character(), 0);
        g.step();
        CHECK(g.c.state == LoginState::normal);
    }
}

/* ---- leaving ---- */

TEST_CASE("leaving: he is off the map with his light and forgets all he was doing; the others are told")
{
    BlankWorld w;
    ClientPlayer me({.name = "Ann"}), other({.name = "Bob", .x = ARENA_X + 5, .y = ARENA_Y}, MAXPLAYER - 2);
    Character c = me.c;
    const int light = Tile::at(ARENA_X, ARENA_Y)->light;

    game().clock.set_mode(Clock::Mode::simulated);
    c->temple_x = ARENA_X;
    c->temple_y = ARENA_Y;
    c->light = 40;
    game().map.add_light(ARENA_X, ARENA_Y, 40);
    c->tox = ARENA_X + 1; /* half a step done */
    Tile::at(ARENA_X + 1, ARENA_Y)->to_ch = (unsigned)c.nr();
    other.c->enemy[2] = (unsigned short)c.nr();
    c->status = 40;
    c->status2 = 3;
    c->dir = DX_UP;
    c->escape_timer = 9;
    c->enemy[0] = c->enemy[3] = 77;
    c->attack_cn = 77;
    c->skill_nr = c->use_nr = c->misc_action = c->stunned = c->retry = 1;
    c.walk_to(1, 1);
    c->player.afk = 1;
    c->player.group_members[0] = c->player.group_members[GROUP_MEMBERS - 1] = 77;
    c->any.following = c->any.follow_suspend = c->any.queued_spells = 1;
    c->player.dont_fight_back = 1;

    game().login.log_out(c, me.ear.nr, LO_TAVERN);
    CHECK(c->used == USE_NONACTIVE);
    CHECK(c->connection == 0);
    CHECK(c->x == 0);
    CHECK(c->y == 0);
    CHECK(c->tox == 0);
    CHECK(Tile::at(ARENA_X, ARENA_Y)->ch == 0);
    CHECK(Tile::at(ARENA_X + 1, ARENA_Y)->to_ch == 0);
    CHECK(Tile::at(ARENA_X, ARENA_Y)->light == light);
    CHECK(other.c->enemy[2] == 0);
    CHECK(c->status == 0);
    CHECK(c->status2 == 0);
    CHECK(c->dir == 1);
    CHECK(c->escape_timer == 0);
    CHECK(c->enemy[0] == 0);
    CHECK(c->enemy[3] == 0);
    CHECK(c->attack_cn == 0);
    CHECK(c->skill_nr == 0);
    CHECK_FALSE(c.is_walking());
    CHECK(c->use_nr == 0);
    CHECK(c->misc_action == 0);
    CHECK(c->stunned == 0);
    CHECK(c->retry == 0);
    CHECK(c->player.afk == 0);
    CHECK(c->player.group_members[0] == 0);
    CHECK(c->player.group_members[GROUP_MEMBERS - 1] == 0);
    CHECK(c->any.following == 0);
    CHECK(c->any.follow_suspend == 0);
    CHECK(c->any.queued_spells == 0);
    CHECK(c->player.dont_fight_back == 1); /* a setting stays */
    CHECK(c->logout_date == merc_time());
    CHECK(c.has(CF_SAVEME));
    CHECK(all_told(other.ear) == "Ann left the game.\n");
    CHECK(me.ear.c.state == LoginState::exit);
}

TEST_CASE("a new character: with every character slot taken the client hears there is no room")
{
    Lobby w;
    Guest g;

    for (int cn = 1; cn < MAXCHARS; cn++) {
        Character(cn)->used = USE_NONACTIVE;
    }
    g.comes_in(new_one());
    CHECK(refused(g, LO_NOROOM));
    CHECK(world.chars[0].used == USE_EMPTY);
    CHECK(world.chars[0].connection == 0);
}

TEST_CASE("leaving: a character whose client is gone has no connection, one who came in on another keeps it")
{
    BlankWorld w;
    ClientPlayer me;

    game().login.leave(me.ear.nr);
    CHECK(me.ear.c.state == LoginState::exit);
    CHECK(me.c->connection == 0);
    me.c->connection = MAXPLAYER - 3; /* he is back already, on another connection */
    game().login.leave(me.ear.nr);
    CHECK(me.c->connection == MAXPLAYER - 3);
}

TEST_CASE("leaving: a lag scroll goes into the hand when the backpack is full, and nowhere when that is taken too")
{
    for (bool hand_full : {false, true}) {
        INFO("hand full ", hand_full);
        BlankWorld w;
        ClientPlayer me;

        define_item_template(IT_LAGSCROLL, {.name = "Lag Scroll"});
        me.c->temple_x = ARENA_X - 30;
        me.c->temple_y = ARENA_Y;
        for (int slot = 0; slot < MAXINV; slot++) {
            carry_item(me.c, Carried::pack, slot, {.name = "stone"});
        }
        if (hand_full) {
            carry_item(me.c, Carried::hand, 0, {.name = "stone"});
        }
        game().login.log_out(me.c, me.ear.nr, LO_IDLE);
        int scrolls = 0;

        for (Item it : Item::all()) {
            if (it->temp == IT_LAGSCROLL) {
                scrolls++;
                CHECK(it->carried == (unsigned)me.c.nr());
                CHECK(me.c.hand().holds(it));
            }
        }
        CHECK(scrolls == !hand_full);
    }
}

TEST_CASE("leaving: a lag scroll to come back is given to who drops out further than ten tiles from his temple")
{
    const struct {
        const char *name;
        int reason, away;
        unsigned long long flags; /* of the tile */
        bool scroll;
    } rows[] = {{"idle", LO_IDLE, 11, 0, true},
                {"shutdown", LO_SHUTDOWN, 11, 0, true},
                {"no reason", 0, 11, 0, true},
                {"near", LO_IDLE, 10, 0, false},
                {"where no scroll works", LO_IDLE, 11, MF_NOLAG, false},
                {"by a tavern", LO_TAVERN, 11, 0, false},
                {"kicked", LO_KICKED, 11, 0, false}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        BlankWorld w;
        ClientPlayer me;

        define_item_template(IT_LAGSCROLL, {.name = "Lag Scroll"});
        globals()->ticker = 4711;
        me.c->temple_x = ARENA_X - r.away + 4;
        me.c->temple_y = ARENA_Y + 4;
        Tile::at(ARENA_X, ARENA_Y)->flags |= r.flags;
        game().login.log_out(me.c, me.ear.nr, r.reason);
        CHECK(me.c->used == USE_NONACTIVE);
        CHECK((me.c->item[0] != 0) == r.scroll);
        if (r.scroll) {
            Item it(me.c->item[0]);
            CHECK(it->temp == IT_LAGSCROLL);
            CHECK(it->carried == (unsigned)me.c.nr());
            CHECK(TeleScrollData(it).x() == ARENA_X);
            CHECK(TeleScrollData(it).y() == ARENA_Y);
            CHECK(TeleScrollData(it).lagtime() == 4711);
        }
    }
}

TEST_CASE("leaving: only through his own connection, or none; a reason is told to the client")
{
    BlankWorld w;
    ClientPlayer me;
    Guest stranger(MAXPLAYER - 3);

    game().login.log_out(me.c, stranger.c.nr(), LO_TAVERN); /* somebody else's: only that one goes */
    CHECK(me.c->used == USE_ACTIVE);
    CHECK(refused(stranger, LO_TAVERN));

    game().login.log_out(me.c, 0, LO_TAVERN); /* no connection: he goes, nobody is told */
    CHECK(me.c->used == USE_NONACTIVE);
    CHECK(me.ear.c.state == LoginState::normal);

    me.c->used = USE_ACTIVE;
    me.c->connection = me.ear.nr;
    messages(me.ear);
    game().login.log_out(me.c, me.ear.nr, 0); /* no reason: the connection stays */
    CHECK(me.c->used == USE_NONACTIVE);
    CHECK(messages(me.ear).empty());
    CHECK(me.ear.c.state == LoginState::normal);
}

TEST_CASE("leaving: a monster an imp plays is itself again, and is not taken from the game")
{
    BlankWorld w;
    Character imp = make_player({.name = "Imp", .flags = CF_IMP | CF_CCP});
    Character npc = make_npc({.name = "Rat", .x = ARENA_X + 3, .y = ARENA_Y});

    npc->flags |= CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR;
    npc->any.usurped_by = imp.nr();
    game().login.log_out(npc, 0, LO_SHUTDOWN);
    CHECK_FALSE(npc.has(CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR));
    CHECK(npc->used == USE_ACTIVE);
    CHECK(Tile::at(ARENA_X + 3, ARENA_Y)->ch == (unsigned)npc.nr());
    CHECK(imp->used == USE_ACTIVE); /* his body waits for him */
    imp->flags &= ~(unsigned long long)CF_CCP;
    npc->flags |= CF_USURP;
    game().login.log_out(npc, 0, LO_SHUTDOWN);
    CHECK(imp->used == USE_NONACTIVE); /* one that does not wait goes too */
}

TEST_CASE("a connection that ended is closed after fifteen seconds; one that says nothing for a minute is sent away")
{
    Lobby w;
    Guest g;

    g.c.state = LoginState::exit;
    g.c.lasttick = globals()->ticker - seconds(15);
    g.step();
    CHECK(g.c.sock != 0);
    g.c.lasttick--;
    CHECK(has(logged([&] { g.step(); }), "Connection closed (LoginState::exit)"));
    CHECK(g.c.sock == 0);

    Guest quiet;
    quiet.c.lasttick = globals()->ticker - minutes(1);
    quiet.step();
    CHECK(quiet.sent().empty());
    quiet.c.lasttick--;
    quiet.step();
    CHECK(refused(quiet, LO_IDLE));
}
