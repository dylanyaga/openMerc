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
 * What a playing client asks for (game/commands/command_parser.cpp): when a
 * message is acted on (in the game or not, stunned or not, what counts as
 * activity), then each message by itself: orders, the inventory, looking,
 * trading, raising values, build mode, the settings, chat, and leaving by
 * F12. The messages arrive as a client sends them (client_player.h).
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <functional>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "app/game.h"
#include "net/connection.h"
#include "Common/itemdrivers.h"
#include "game/items/item_data.h"

#include "fixture.h"
#include "client_player.h"

namespace {

constexpr unsigned OFF = 0x10000; /* the first position a client cannot mean */

/* the log lines among what a client was sent, as one text */
std::string text_of(const std::vector<merc_Envelope> &all)
{
    std::string s;

    for (const merc_Envelope &e : all) {
        if (e.which_body == merc_Envelope_log_tag) {
            s += e.body.log.text;
        }
    }
    return s;
}

/* how many of the messages are of this kind */
int count_of(const std::vector<merc_Envelope> &all, pb_size_t tag)
{
    int n = 0;

    for (const merc_Envelope &e : all) {
        n += e.which_body == tag;
    }
    return n;
}

/* a client, a merchant beside him, something in his backpack and on the ground, and every message a client sends with
   a way to see that it was acted on (all but the one to leave the game) */
struct Messages {
    enum When {
        always,  /* also when stunned, and nothing is said about it */
        told_so, /* also when stunned, and he is told he is */
        never    /* not when stunned, and he is told he is */
    };
    struct Message {
        const char *name;
        merc_Envelope envelope;
        When stunned;
        bool activity;
        std::function<bool()> done;
    };

    BlankWorld w;
    ClientPlayer me{{.name = "Tester", .attrib = 10, .skill = 5}};
    Character keeper;
    std::vector<merc_Envelope> answers;
    std::string text;
    std::vector<Message> all;

    Messages()
    {
        keeper = make_npc({.name = "Keeper", .flags = CF_MERCHANT, .x = ARENA_X + 1, .y = ARENA_Y});
        make_item({.value = 1000, .carrier = keeper});
        copy_text(carry_item(me.c, Carried::pack, 7)->description, "A thing in the backpack.");
        copy_text(make_item({.x = ARENA_X, .y = ARENA_Y + 1})->description, "A thing on the ground.");

        const int co = keeper.nr();
        auto acts = [this](int action) {
            return [this, action] {
                return me.c->misc_action == (unsigned)action;
            };
        };
        auto says = [this](const char *part) {
            return [this, part] {
                return has(text, part);
            };
        };
        auto sends = [this](pb_size_t tag) {
            return [this, tag] {
                return count_of(answers, tag) == 1;
            };
        };

        all = {
                {"stat", ask_stat(AT_WILL, 1), always, true, [this] { return me.c->attrib[AT_WILL][ST_BARE] == 11; }},
                {"say", ask_say("hello"), always, true, says("Tester: \"hello\"")},
                {"user data", ask_user_data("", ""), always, true, says("Account data received.")},
                {"tick reply", ask_tick_reply(4711), always, false, [this] { return me.ear.c.rtick == 4711; }},
                {"look", ask_look(co), always, true, sends(merc_Envelope_look_at_tag)},
                {"auto look", ask_auto_look(co), always, false, sends(merc_Envelope_look_at_tag)},
                {"describe", ask_describe(merc_Describe_Place_BACKPACK, 7), always, false,
                 sends(merc_Envelope_item_info_tag)},
                {"skill", ask_skill(9, 0), told_so, true, [this] { return me.c->skill_nr == 9; }},
                {"look in the backpack", ask_inv_look(7), told_so, true, says("A thing in the backpack.")},
                {"use what is worn", ask_inv(5, 4), told_so, true, [this] { return me.c->use_nr == 4; }},
                {"look at the ground", ask_look_item(ARENA_X, ARENA_Y + 1), told_so, true,
                 says("A thing on the ground.")},
                {"give", ask_give(co), told_so, true, acts(DR_GIVE)},
                {"turn", ask_turn(1, 1), told_so, true, acts(DR_TURN)},
                {"drop", ask_drop(1, 1), told_so, true, acts(DR_DROP)},
                {"pick up", ask_pickup(1, 1), told_so, true, acts(DR_PICKUP)},
                {"use", ask_use(1, 1), told_so, true, acts(DR_USE)},
                {"attack", ask_attack(co), told_so, true, [this, co] { return me.c->attack_cn == co; }},
                {"mode", ask_mode(2), told_so, true, [this] { return me.c->mode == 2; }},
                {"move", ask_move(12, 34), told_so, true, [this] { return me.c->goto_x == 12; }},
                {"reset", ask_reset(), told_so, true, [this] { return me.c->goto_x == 0; }},
                {"shop", ask_shop((unsigned)co, false, 0), never, true, says("You cannot afford that.")},
        };
    }
    /* the message arrives for a player busy with something none of the messages asks for */
    void arrives(const Message &m, bool stunned)
    {
        me.c->stunned = stunned;
        me.c->points = 100000;
        me.c->attrib[AT_WILL][ST_BARE] = 10;
        me.c->attrib[AT_WILL][ST_MAX] = 50;
        me.c->player.say_count = 0;
        me.c->attack_cn = 0;
        me.c->goto_x = 99;
        me.c->skill_nr = 1;
        me.c->use_nr = 1;
        me.c->misc_action = DR_BOW;
        me.c->mode = 1;
        me.ear.c.rtick = 0;
        me.ear.c.lasttick = me.ear.c.lasttick2 = 5;
        globals()->ticker = 1000;
        answers = me.answers(m.envelope);
        text = text_of(answers);
    }
};

const char *const stunned_text = "You have been stunned. You cannot move.\n";

} // namespace

TEST_CASE("client messages: a player in the game is obeyed, and nothing is done before the login ends or after leaving")
{
    Messages t;

    REQUIRE(t.all.size() == 21);
    for (const Messages::Message &m : t.all) {
        INFO("row: ", m.name);
        t.me.ear.c.state = LoginState::normal;
        t.arrives(m, false);
        CHECK(m.done());
        CHECK_FALSE(has(t.text, "stunned"));

        for (LoginState s :
             {LoginState::connect, LoginState::new_challenge, LoginState::login_challenge, LoginState::newlogin,
              LoginState::login, LoginState::newcap, LoginState::cap, LoginState::exit}) {
            INFO("state ", (int)s);
            t.me.ear.c.state = s;
            t.arrives(m, false);
            CHECK_FALSE(m.done());
            CHECK(t.answers.empty());
            CHECK(t.me.ear.c.lasttick2 == 5);
        }
    }
}

TEST_CASE(
        "client messages: a stunned player still speaks and looks, his orders are taken with a warning, and he cannot "
        "trade")
{
    Messages t;

    for (const Messages::Message &m : t.all) {
        INFO("row: ", m.name);
        t.arrives(m, true);
        CHECK(m.done() == (m.stunned != Messages::never));
        CHECK(has(t.text, stunned_text) == (m.stunned != Messages::always));
    }
}

TEST_CASE("client messages: what the client sends by itself (tick replies, hovers, looks at names) is no activity")
{
    Messages t;

    for (const Messages::Message &m : t.all) {
        INFO("row: ", m.name);
        t.arrives(m, false);
        CHECK(t.me.ear.c.lasttick2 == (m.activity ? 1000u : 5u));
        /* only the reply to a tick shows that the connection is alive */
        CHECK(t.me.ear.c.lasttick == (m.envelope.which_body == merc_Envelope_tick_reply_tag ? 1000u : 5u));
    }
}

TEST_CASE("client messages: a message only the server sends is logged and does nothing")
{
    BlankWorld w;
    ClientPlayer me;
    const merc_Envelope log = ask(merc_Envelope_log_tag, [](auto &b) { b.log.font = 1; });

    me.ear.c.lasttick2 = 5;
    globals()->ticker = 1000;
    const std::string logs = logged([&] { me.send(log); });

    CHECK(has(logs, "Unknown message " + std::to_string(merc_Envelope_log_tag) + " in state 10"));
    CHECK(me.ear.c.lasttick2 == 5);
    CHECK(me.ear.c.state == LoginState::normal);
}

TEST_CASE("client messages: one byte that starts no message logs the client out")
{
    BlankWorld w;
    ClientPlayer me;

    me.ear.c.inbuf[0] = CL_PROTO + 1;
    me.ear.c.in_len = 0;
    game().client_commands.read_input(me.ear.c); /* nothing has arrived */
    CHECK(me.ear.c.state == LoginState::normal);
    me.ear.c.in_len = 1;
    game().client_commands.read_input(me.ear.c);
    CHECK(me.ear.c.state == LoginState::exit);
}

namespace {

/* what a character is about to do */
struct Doing {
    int attack, goto_x, action;
    unsigned x, y; /* the action's target */
};

Doing doing(Character c)
{
    return {(int)c->attack_cn, (int)c->goto_x, (int)c->misc_action, (unsigned)c->misc_target1,
            (unsigned)c->misc_target2};
}

/* busy with everything at once, and following someone */
void be_busy(Character c)
{
    c->attack_cn = 77;
    c->goto_x = 5;
    c->goto_y = 6;
    c->misc_action = DR_WAVE;
    c->misc_target1 = c->misc_target2 = 0;
    c->cerrno = 9;
    c->use_nr = 3;
    c->skill_nr = 4;
    c->any.follow_suspend = 0;
    globals()->ticker = 1234;
}

} // namespace

TEST_CASE("orders: each one takes the place of what the player was doing, and stops him following for a while")
{
    BlankWorld w;
    ClientPlayer me;
    Character other = make_npc({.name = "Other", .x = ARENA_X + 2, .y = ARENA_Y});
    const struct {
        const char *name;
        merc_Envelope m;
        Doing want;
    } rows[] = {
            {"move", ask_move(12, 34), {0, 12, 0, 0, 0}},
            {"reset", ask_reset(), {0, 0, 0, 0, 0}},
            {"turn", ask_turn(12, 34), {0, 0, DR_TURN, 12, 34}},
            {"drop", ask_drop(12, 34), {0, 0, DR_DROP, 12, 34}},
            {"pick up", ask_pickup(12, 34), {0, 0, DR_PICKUP, 12, 34}},
            {"use", ask_use(12, 34), {0, 0, DR_USE, 12, 34}},
            {"give", ask_give(other.nr()), {0, 0, DR_GIVE, (unsigned)other.nr(), 0}},
            {"attack", ask_attack(other.nr()), {other.nr(), 0, 0, 0, 0}},
    };

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        be_busy(me.c);
        me.send(r.m);
        const Doing got = doing(me.c);
        CHECK(got.attack == r.want.attack);
        CHECK(got.goto_x == r.want.goto_x);
        CHECK(got.action == r.want.action);
        CHECK(got.x == r.want.x);
        CHECK(got.y == r.want.y);
        CHECK(me.c->cerrno == 0);
        CHECK(me.c->any.follow_suspend == 1234);
    }

    be_busy(me.c);
    me.send(ask_move(12, 34));
    CHECK(me.c->goto_y == 34);
    CHECK(me.c->use_nr == 3); /* an item or a skill about to be used is not forgotten by an order... */
    CHECK(me.c->skill_nr == 4);
    be_busy(me.c);
    me.send(ask_reset()); /* ...only by a reset */
    CHECK(me.c->goto_y == 0);
    CHECK(me.c->use_nr == 0);
    CHECK(me.c->skill_nr == 0);
}

TEST_CASE("orders: a position is at most 65535 each way; one past that is dropped")
{
    BlankWorld w;
    ClientPlayer me;
    merc_Envelope (*const asks[])(unsigned, unsigned) = {ask_move, ask_turn, ask_drop, ask_pickup, ask_use};

    for (size_t n = 0; n < std::size(asks); n++) {
        INFO("order ", n);
        be_busy(me.c);
        me.send(asks[n](OFF, 7));
        CHECK(doing(me.c).attack == 77);
        me.send(asks[n](7, OFF));
        CHECK(doing(me.c).attack == 77);
        me.send(asks[n](OFF - 1, OFF - 1));
        CHECK(doing(me.c).attack == 0);
    }
}

TEST_CASE("orders: attacking or giving to a number no character can have is ignored")
{
    BlankWorld w;
    ClientPlayer me;

    for (int co : {-1, MAXCHARS, MAXCHARS + 1}) {
        INFO("character ", co);
        be_busy(me.c);
        me.send(ask_attack(co));
        CHECK(doing(me.c).attack == 77);
        me.send(ask_give(co));
        CHECK(doing(me.c).action == DR_WAVE);
    }
    me.send(ask_give(MAXCHARS - 1));
    CHECK(doing(me.c).action == DR_GIVE);
    CHECK(doing(me.c).x == MAXCHARS - 1);
    me.send(ask_attack(MAXCHARS - 1));
    CHECK(doing(me.c).attack == MAXCHARS - 1);
    me.send(ask_attack(0)); /* nobody: he stops attacking */
    CHECK(doing(me.c).attack == 0);
    be_busy(me.c);
    me.send(ask_give(0)); /* taken too; giving to nobody fails when he gets to it */
    CHECK(doing(me.c).action == DR_GIVE);
}

TEST_CASE(
        "attacking: it is logged, and a follower of the Purple One who goes for a player is remembered as his attacker")
{
    BlankWorld w;
    ClientPlayer me({.name = "Purple", .kindred = KIN_MERCENARY | KIN_MALE | KIN_PURPLE});
    Character player = make_player({.name = "Victim", .x = ARENA_X + 2, .y = ARENA_Y});
    Character npc = make_npc({.name = "Rat", .x = ARENA_X + 4, .y = ARENA_Y});

    globals()->ticker = 1234;
    const std::string logs = logged([&] { me.send(ask_attack(npc.nr())); });
    CHECK(has(logs, "Trying to attack Rat (" + num(npc) + ")"));
    CHECK(me.c->player.attack_victim == 0);

    me.send(ask_attack(player.nr()));
    CHECK(me.c->player.attack_victim == player.nr());
    CHECK(me.c->player.attack_time == 1234);
}

TEST_CASE("the backpack: the hand and a slot trade places")
{
    BlankWorld w;
    ClientPlayer me;
    Item held = carry_item(me.c, Carried::hand);
    Item first = carry_item(me.c, Carried::pack, 0);

    me.c->flags &= ~CF_UPDATE;
    me.send(ask_inv(0, 0));
    CHECK(me.c.hand().holds(first));
    CHECK(me.c->item[0] == (unsigned)held.nr());
    CHECK(me.c.has(CF_UPDATE));

    me.send(ask_inv(0, MAXINV - 1)); /* into an empty slot */
    CHECK(me.c.hand().empty());
    CHECK(me.c->item[MAXINV - 1] == (unsigned)first.nr());

    me.send(ask_inv(0, 0)); /* and out into an empty hand */
    CHECK(me.c.hand().holds(held));
    CHECK(me.c->item[0] == 0);
}

TEST_CASE("the backpack: a slot that is none, a stunned player and a lag scroll change nothing")
{
    BlankWorld w;
    ClientPlayer me;
    Item held = carry_item(me.c, Carried::hand);
    Item stored = carry_item(me.c, Carried::pack, 3);

    me.send(ask_inv(0, -1));
    me.send(ask_inv(0, MAXINV)); /* the first worn slot, were it not refused */
    CHECK(me.c.hand().holds(held));
    CHECK(me.c->worn[0] == 0);

    me.c->stunned = 1;
    me.send(ask_inv(0, 3));
    CHECK(me.c.hand().holds(held));
    me.c->stunned = 0;

    const int temp = stored->temp;
    stored->temp = IT_LAGSCROLL;
    me.send(ask_inv(0, 3));
    CHECK(me.c.hand().holds(held));
    CHECK(me.c->item[3] == (unsigned)stored.nr());

    stored->temp = temp; /* nothing else kept it from being taken */
    me.send(ask_inv(0, 3));
    CHECK(me.c.hand().holds(stored));
}

TEST_CASE("the backpack: money in the hand goes into the purse, whichever slot is clicked, and the slot stays as it is")
{
    BlankWorld w;
    ClientPlayer me;
    Item stored = carry_item(me.c, Carried::pack, 3);

    me.c->gold = 100;
    me.c.hand().hold_money(250);
    me.send(ask_inv(0, 3));
    CHECK(me.c->gold == 350);
    CHECK(me.c.hand().empty());
    CHECK(me.c->item[3] == (unsigned)stored.nr());
}

TEST_CASE("the worn places: the hand and a place trade, unless the player is stunned")
{
    BlankWorld w;
    ClientPlayer me;
    Item ring = carry_item(me.c, Carried::worn, WN_HEAD);

    me.c->stunned = 1;
    me.send(ask_inv(1, WN_HEAD));
    CHECK(me.c->worn[WN_HEAD] == (unsigned)ring.nr());
    CHECK(me.c.hand().empty());

    me.c->stunned = 0;
    me.send(ask_inv(1, WN_HEAD));
    CHECK(me.c->worn[WN_HEAD] == 0);
    CHECK(me.c.hand().holds(ring));
}

TEST_CASE("the purse: money is taken into an empty hand, from one silver up to all there is")
{
    BlankWorld w;
    ClientPlayer me;
    const struct {
        int asked, hand, left;
    } rows[] = {{200, 200, 300}, {1, 1, 499}, {500, 500, 0}, {501, 0, 500}, {0, 0, 500}, {-1, 0, 500}, {-500, 0, 500}};

    for (const auto &r : rows) {
        INFO("asked for ", r.asked);
        me.c->gold = 500;
        me.c.hand().clear();
        me.c->flags &= ~CF_UPDATE;
        me.send(ask_inv(2, r.asked));
        CHECK(me.c.hand().money() == r.hand);
        CHECK(me.c->gold == r.left);
        CHECK(me.c.has(CF_UPDATE) == (r.hand > 0));
    }

    me.c->gold = 500;
    me.c.hand().hold_money(3); /* a hand that holds something takes none */
    me.send(ask_inv(2, 100));
    CHECK(me.c.hand().money() == 3);
    me.c.hand().clear();
    me.c->stunned = 1;
    me.send(ask_inv(2, 100));
    CHECK(me.c.hand().empty());
    CHECK(me.c->gold == 500);
    me.c->stunned = 0;
    me.send(ask_inv(2, 100));
    CHECK(me.c.hand().money() == 100);
}

TEST_CASE("using an item: worn places come before the backpack's slots, and the target is a character or nobody")
{
    BlankWorld w;
    ClientPlayer me;
    constexpr int USE_WORN = 5, USE_PACK = 6, NOTHING = 99;
    const struct {
        int action, slot, use_nr;
    } rows[] = {
            {USE_WORN, 0, 0},        {USE_WORN, MAXWORN - 1, MAXWORN - 1},
            {USE_WORN, -1, NOTHING}, {USE_WORN, MAXWORN, NOTHING},
            {USE_PACK, 0, MAXWORN},  {USE_PACK, MAXINV - 1, MAXWORN + MAXINV - 1},
            {USE_PACK, -1, NOTHING}, {USE_PACK, MAXINV, NOTHING},
    };

    for (const auto &r : rows) {
        INFO("action ", r.action, " slot ", r.slot);
        me.c->use_nr = NOTHING;
        me.c->skill_target1 = 0;
        me.send(ask_inv(r.action, r.slot, 42));
        CHECK(me.c->use_nr == r.use_nr);
        CHECK(me.c->skill_target1 == (r.use_nr == NOTHING ? 0 : 42));
    }
    for (int action : {USE_WORN, USE_PACK}) {
        for (auto [co, target] : {std::pair{1, 1}, {MAXCHARS - 1, MAXCHARS - 1}, {0, 0}, {-1, 0}, {MAXCHARS, 0}}) {
            INFO("action ", action, " on ", co);
            me.c->skill_target1 = 55;
            me.send(ask_inv(action, 0, co));
            CHECK(me.c->skill_target1 == target);
        }
    }
}

TEST_CASE("looking at one's things: the text of the item in the worn place or the slot, nothing for an empty or wrong "
          "one")
{
    BlankWorld w;
    ClientPlayer me;

    for (int slot : {0, MAXWORN - 1}) {
        format_text(carry_item(me.c, Carried::worn, slot)->description, "Worn %d.", slot);
    }
    for (int slot : {0, MAXINV - 1}) {
        format_text(carry_item(me.c, Carried::pack, slot)->description, "Packed %d.", slot);
    }
    const struct {
        merc_Envelope m;
        const char *text;
    } rows[] = {
            {ask_inv(7, 0), "Worn 0.\n"},
            {ask_inv(7, MAXWORN - 1), "Worn 19.\n"},
            {ask_inv(7, 1), ""},
            {ask_inv(7, -1), ""},
            {ask_inv(7, MAXWORN), ""},
            {ask_inv(8, 0), "Packed 0.\n"},
            {ask_inv(8, MAXINV - 1), "Packed 39.\n"},
            {ask_inv(8, 1), ""},
            {ask_inv(8, -1), ""},
            {ask_inv(8, MAXINV), ""},
            {ask_inv_look(0), "Packed 0.\n"},
            {ask_inv_look(MAXINV - 1), "Packed 39.\n"},
            {ask_inv_look(1), ""},
            {ask_inv_look(-1), ""},
            {ask_inv_look(MAXINV), ""},
    };

    for (size_t n = 0; n < std::size(rows); n++) {
        INFO("row ", n);
        CHECK(me.send(rows[n].m) == rows[n].text);
    }
}

TEST_CASE("the inventory: an action that does not exist is logged and does nothing")
{
    BlankWorld w;
    ClientPlayer me;
    Item held = carry_item(me.c, Carried::hand);

    for (int action : {3, 4, 9, -1}) {
        INFO("action ", action);
        const std::string logs = logged([&] { me.send(ask_inv(action, 0)); });
        CHECK(has(logs, "Unknown CMD-INV-what " + std::to_string(action)));
        CHECK(me.c.hand().holds(held));
    }
    CHECK_FALSE(has(logged([&] { me.send(ask_inv(0, 0)); }), "Unknown"));
}

TEST_CASE("the pace: slow, normal and fast; another one is refused")
{
    BlankWorld w;
    ClientPlayer me;
    const char *const names[] = {"0 (Slow)", "1 (Normal)", "2 (Fast)"};

    for (int mode : {2, 0, 1}) {
        INFO("mode ", mode);
        me.c->flags &= ~CF_UPDATE;
        const std::string logs = logged([&] { me.send(ask_mode(mode)); });
        CHECK(me.c->mode == mode);
        CHECK(me.c.has(CF_UPDATE));
        CHECK(has(logs, std::string("Speed mode: ") + names[mode]));
    }
    for (int mode : {-1, 3, 256}) {
        INFO("mode ", mode);
        me.send(ask_mode(mode));
        CHECK(me.c->mode == 1);
    }
}

TEST_CASE("looking at a character: a click opens the look window, the client's own look is a quiet one")
{
    BlankWorld w;
    ClientPlayer me;
    Character other = make_npc({.name = "Other", .x = ARENA_X + 2, .y = ARENA_Y});

    copy_text(other->description, "A tall stranger.");
    for (bool quiet : {false, true}) {
        INFO("quiet ", quiet);
        const unsigned co = (unsigned)other.nr();
        std::vector<merc_Envelope> got = me.answers(quiet ? ask_auto_look(co) : ask_look(co));
        REQUIRE(count_of(got, merc_Envelope_look_at_tag) == 1);
        for (const merc_Envelope &e : got) {
            if (e.which_body == merc_Envelope_look_at_tag) {
                CHECK(e.body.look_at.quiet == quiet);
                CHECK(e.body.look_at.cn == co);
                CHECK_FALSE(e.body.look_at.depot);
            }
        }
        CHECK(has(text_of(got), "A tall stranger.\n") == !quiet);
    }
}

TEST_CASE("looking at a character: one the player cannot see and a body beside him show nothing")
{
    BlankWorld w;
    ClientPlayer me;
    Character other = make_npc({.name = "Other", .x = ARENA_X + 1, .y = ARENA_Y});
    const unsigned co = (unsigned)other.nr();

    CHECK_FALSE(me.answers(ask_look(co)).empty());
    other->flags |= CF_INVISIBLE | CF_GOD;
    REQUIRE_FALSE(me.c.sees(other));
    CHECK(me.answers(ask_look(co)).empty());
    other->flags = CF_BODY; /* only the loot window shows a body */
    CHECK(me.answers(ask_look(co)).empty());
}

TEST_CASE("the depot: looking at it and taking from it need the depot mark; a character number holding the old mark is "
          "dropped")
{
    BlankWorld w;
    ClientPlayer me;
    const unsigned self = (unsigned)me.c.nr();
    Item stored = carry_item(me.c, Carried::pack, 0);

    Tile::at(me.c->x, me.c->y)->flags |= MF_BANK;
    me.c->item[0] = 0;
    me.c->depot[5] = (unsigned)stored.nr();

    for (merc_Envelope (*look)(unsigned, bool) : {ask_look, ask_auto_look}) {
        CHECK(me.answers(look(self | 0x8000, false)).empty());
        CHECK(me.answers(look(self | 0x8000, true)).empty());
        std::vector<merc_Envelope> got = me.answers(look(self, true));
        REQUIRE(count_of(got, merc_Envelope_look_at_tag) == 1);
        CHECK(got[0].body.look_at.depot);
        CHECK(count_of(me.answers(look(self, false)), merc_Envelope_look_slots_tag) == 0);
    }

    me.send(ask_shop(self | 0x8000, false, 5));
    me.send(ask_shop(self | 0x8000, true, 5));
    me.send(ask_shop(self, false, 5)); /* he is no merchant */
    CHECK(me.c->depot[5] == (unsigned)stored.nr());
    CHECK(has(me.send(ask_shop(self, true, 5)), "You took the thing from your depot."));
    CHECK(me.c->depot[5] == 0);
    CHECK(me.c->item[0] == (unsigned)stored.nr());
}

TEST_CASE("trading: the slot of the merchant's wares is bought")
{
    BlankWorld w;
    ClientPlayer me;
    Character keeper = make_npc({.name = "Keeper", .flags = CF_MERCHANT, .x = ARENA_X + 1, .y = ARENA_Y});
    Item ware = make_item({.value = 100, .carrier = keeper});

    me.c->skill[SK_BARTER][ST_TOTAL] = 0; /* he pays four times the value */
    me.c->gold = 1000;
    REQUIRE(keeper->item[0] == (unsigned)ware.nr());
    CHECK(has(me.send(ask_shop((unsigned)keeper.nr(), false, 0)), "You bought a thing for 4G 0S."));
    CHECK(ware->carried == (unsigned)me.c.nr());
    CHECK(me.c->gold == 600);
}

TEST_CASE("looking at the ground: the item on a tile of the map")
{
    BlankWorld w;
    ClientPlayer me;

    copy_text(make_item({.x = ARENA_X + 1, .y = ARENA_Y + 2})->description, "A stone.");
    CHECK(me.send(ask_look_item(ARENA_X + 1, ARENA_Y + 2)) == "A stone.\n");
    CHECK(me.send(ask_look_item(ARENA_X + 2, ARENA_Y + 1)).empty()); /* nothing there */
    /* past the map's edges, where the tile number would be another tile's */
    CHECK(me.send(ask_look_item(ARENA_X + 1 + MAPX, ARENA_Y + 1)).empty());
    CHECK(me.send(ask_look_item(ARENA_X, MAPY)).empty());
    CHECK(me.send(ask_look_item(OFF + ARENA_X + 1, ARENA_Y + 2)).empty());
}

TEST_CASE("looking at the ground: the map's first row and column are part of it")
{
    BlankWorld w;
    ClientPlayer me({.x = 2, .y = 2});

    for (auto [x, y] : {std::pair{0, 2}, {2, 0}}) {
        INFO(x, ",", y);
        Item it = carry_item(me.c, Carried::hand);
        me.c.hand().clear();
        copy_text(it->description, "A stone.");
        it->carried = 0;
        it->x = (short)x;
        it->y = (short)y;
        Tile::at(x, y)->it = (unsigned)it.nr();
        CHECK(me.send(ask_look_item((unsigned)x, (unsigned)y)) == "A stone.\n");
    }
}

TEST_CASE("hovering: an item on the ground is told about only when the player sees it")
{
    BlankWorld w;
    ClientPlayer me;

    for (auto [x, seen] : {std::pair{ARENA_X + 1, true}, {ARENA_X + 100, false}}) {
        INFO("x ", x);
        make_item({.x = x, .y = ARENA_Y});
        std::vector<merc_Envelope> got = me.answers(ask(merc_Envelope_describe_tag, [&, x = x](auto &b) {
            b.describe.place = merc_Describe_Place_GROUND;
            b.describe.x = (unsigned)x;
            b.describe.y = ARENA_Y;
        }));
        REQUIRE(got.size() == 1);
        REQUIRE(got[0].which_body == merc_Envelope_item_info_tag);
        CHECK(got[0].body.item_info.found == seen);
    }
}

namespace {

/* a value that experience raises, as the message numbers it */
struct Raised {
    const char *name;
    int which;
    std::function<int()> value;
};

} // namespace

TEST_CASE("raising: 0 to 4 are the attributes, 5 to 7 hitpoints, endurance and mana, from 8 on the skills")
{
    BlankWorld w;
    ClientPlayer me({.attrib = 10, .skill = 10, .hp = 50, .end = 50, .mana = 50});
    Character c = me.c;
    std::vector<Raised> all;

    for (int a = 0; a < MAXATTRIB; a++) {
        c->attrib[a][ST_MAX] = 100;
        all.push_back({"attribute", a, [c, a] { return (int)c->attrib[a][ST_BARE]; }});
    }
    c->hp[ST_MAX] = c->end[ST_MAX] = c->mana[ST_MAX] = 500;
    all.push_back({"hitpoints", 5, [c] { return (int)c->hp[ST_BARE]; }});
    all.push_back({"endurance", 6, [c] { return (int)c->end[ST_BARE]; }});
    all.push_back({"mana", 7, [c] { return (int)c->mana[ST_BARE]; }});
    for (int k = 0; k < MAXSKILL; k++) {
        c->skill[k][ST_MAX] = 100;
        all.push_back({"skill", 8 + k, [c, k] { return (int)c->skill[k][ST_BARE]; }});
    }

    auto values = [&] {
        std::vector<int> v;
        for (const Raised &r : all) {
            v.push_back(r.value());
        }
        return v;
    };
    for (size_t n = 0; n < all.size(); n++) {
        INFO(all[n].name, " ", all[n].which);
        c->points = 10000000;
        std::vector<int> want = values();
        want[n] += 3;
        c->flags &= ~CF_UPDATE;
        me.send(ask_stat(all[n].which, 3));
        CHECK(values() == want); /* that one, three times, and no other */
        CHECK(c.has(CF_UPDATE));
    }
}

TEST_CASE("raising: at most 99 times at once, and nothing but the values there are")
{
    BlankWorld w;
    ClientPlayer me({.attrib = 1});
    Character c = me.c;

    c->points = 2000000000;
    c->attrib[0][ST_MAX] = 250;
    for (int times : {-1, 0, 100, 65536}) {
        INFO("times ", times);
        me.send(ask_stat(0, times));
        CHECK(c->attrib[0][ST_BARE] == 1);
    }
    me.send(ask_stat(0, 99));
    CHECK(c->attrib[0][ST_BARE] == 100);

    /* the numbers past the last skill once raised the bytes after the skills, paid for with points: here each looks
       like a value of 1 that can go up to 10 */
    const size_t row = sizeof(c->skill[0]);
    unsigned char *past = (unsigned char *)&world.chars[c.nr()] + offsetof(struct character, skill) + MAXSKILL * row;
    for (int k = 0; k < MAXSKILL; k++) {
        past[k * row + ST_BARE] = 1;
        past[k * row + ST_MAX] = 10;
    }
    const std::vector<unsigned char> before(past, past + MAXSKILL * row);
    const int points = c->points;
    for (int which = 8 + MAXSKILL; which < 8 + 2 * MAXSKILL; which++) {
        me.send(ask_stat(which, 1));
    }
    me.send(ask_stat(-1, 1));
    CHECK(std::vector<unsigned char>(past, past + MAXSKILL * row) == before);
    CHECK(c->points == points);
}

TEST_CASE("using a skill: one the player has, on a character or nobody")
{
    BlankWorld w;
    ClientPlayer me;
    Character c = me.c;
    const struct {
        int skill, target;
        bool taken;
    } rows[] = {
            {0, 42, true},   {MAXSKILL - 1, 42, true}, {7, 42, false}, /* he does not have it */
            {-1, 42, false}, {MAXSKILL, 42, false},    {0, 0, true},
            {0, -1, false},  {0, MAXCHARS - 1, true},  {0, MAXCHARS, false},
    };

    /* the bytes a skill number past the last would be read from are not zero */
    const size_t row = sizeof(c->skill[0]);
    ((unsigned char *)&world.chars[c.nr()])[offsetof(struct character, skill) + MAXSKILL * row] = 1;
    c->skill[0][ST_BARE] = c->skill[MAXSKILL - 1][ST_BARE] = 1;
    for (const auto &r : rows) {
        INFO("skill ", r.skill, " on ", r.target);
        c->skill_nr = 33;
        c->skill_target1 = 44;
        me.send(ask_skill(r.skill, r.target));
        CHECK(c->skill_nr == (r.taken ? r.skill : 33));
        CHECK(c->skill_target1 == (r.taken ? r.target : 44));
    }
}

namespace {

constexpr unsigned FLAG_MARKER = 0x40000000, SPRITE_MARKER = 0x20000000; /* what a builder's hand holds (build.cpp) */
constexpr int BLOCK_TEMPLATE = 900, STONE_TEMPLATE = 901;

/* a god in build mode, with a flag marker in the first slot of his backpack */
struct BuildingClient : ClientPlayer {
    BuildingClient() : ClientPlayer({.name = "Builder", .flags = CF_BUILDMODE})
    {
        c->item[0] = FLAG_MARKER | MF_NOMONST;
        define_item_template(STONE_TEMPLATE, {.name = "stone"});
        define_item_template(BLOCK_TEMPLATE, {.name = "block", .flags = IF_MOVEBLOCK | IF_SIGHTBLOCK, .sprite = 77});
    }
};

bool marked(int x, int y)
{
    return Tile::at(x, y)->flags & MF_NOMONST;
}

/* how many tiles of the map carry the mark */
int marks()
{
    int n = 0;

    for (int y = 0; y < MAPY; y++) {
        for (int x = 0; x < MAPX; x++) {
            n += marked(x, y);
        }
    }
    return n;
}

} // namespace

TEST_CASE("build mode: a click on a slot takes a copy of its marker, to set single tiles with; a look at it, areas")
{
    BlankWorld w;
    BuildingClient me;
    const unsigned marker = me.c->item[0];

    CHECK(me.send(ask_inv(0, 0)) == "Single mode\n");
    CHECK((unsigned)me.c.hand().marker() == marker);
    CHECK(me.c->item[0] == marker);
    CHECK(me.c->misc_action == DR_SINGLEBUILD);

    me.c.hand().clear();
    CHECK(me.send(ask_inv_look(0)) == "Area mode\n");
    CHECK((unsigned)me.c.hand().marker() == marker);
    CHECK(me.c->misc_action == DR_AREABUILD1);
}

TEST_CASE("build mode: the builder's slots hold no items to wear, use or look at")
{
    BlankWorld w;
    ClientPlayer me;

    carry_item(me.c, Carried::worn, 1);
    carry_item(me.c, Carried::pack, 1);
    for (bool building : {true, false}) {
        INFO("building ", building);
        me.c->flags = building ? me.c->flags | CF_BUILDMODE : me.c->flags & ~(unsigned long long)CF_BUILDMODE;
        me.c->use_nr = 99;
        me.send(ask_inv(5, 1));
        CHECK((me.c->use_nr == 99) == building);
        me.c->use_nr = 99;
        me.send(ask_inv(6, 1));
        CHECK((me.c->use_nr == 99) == building);
        CHECK(me.send(ask_inv(7, 1)).empty() == building);
        CHECK(me.send(ask_inv(8, 1)).empty() == building);
        me.send(ask_inv(1, 1)); /* last: it takes the worn item off */
        CHECK((me.c->worn[1] != 0) == building);
    }
}

TEST_CASE("build mode: turning to a tile on the map tells its values")
{
    BlankWorld w;
    BuildingClient me;
    const int x = ARENA_X + 3, y = ARENA_Y + 4;
    Item it = make_item({.x = x, .y = y});

    Tile::at(x, y)->light = 12;
    Tile::at(x, y)->dlight = 34;
    Tile::at(x, y)->sprite = 56;
    Tile::at(x, y)->fsprite = 78;
    Tile::at(x, y)->flags = MF_INDOORS;
    CHECK(me.send(ask_turn(x, y)) == "x=503, y=504, m=" + std::to_string(XY2M(x, y)) +
                                             ",light=12, indoors=" + std::to_string((long long)MF_INDOORS) +
                                             ", dlight=34.\n" + "ch=0, to_ch=0, it=" + std::to_string(it.nr()) + ".\n" +
                                             "flags=0000 0004\n" + "sprite=56, fsprite=78, decor=0\n");
    CHECK(me.c->misc_action == DR_TURN);

    CHECK_FALSE(me.send(ask_turn(MAPX - 1, MAPY - 1)).empty());
    for (auto [ox, oy] : {std::pair{MAPX, 0}, {0, MAPY}, {65535, 65535}}) {
        INFO(ox, ",", oy);
        CHECK(me.send(ask_turn((unsigned)ox, (unsigned)oy)).empty());
        CHECK(me.c->misc_target1 == (unsigned)ox); /* he turns that way all the same */
    }
    me.c->flags &= ~(unsigned long long)CF_BUILDMODE;
    CHECK(me.send(ask_turn(x, y)).empty());
}

TEST_CASE("build mode: in single mode a drop sets the marker on the tile, and without a mode nothing")
{
    BlankWorld w;
    BuildingClient me;
    const int x = ARENA_X + 3, y = ARENA_Y + 4;

    me.c.hand().hold_marker((int)(FLAG_MARKER | MF_NOMONST));
    me.c->misc_action = DR_IDLE;
    me.send(ask_drop(x, y));
    CHECK(marks() == 0);

    me.c->misc_action = DR_SINGLEBUILD;
    me.send(ask_drop(x, y));
    CHECK(marked(x, y));
    CHECK(marks() == 1);
    CHECK(me.c->misc_action == DR_SINGLEBUILD); /* ready for the next one */
    me.send(ask_drop(x, y));                    /* a flag that is set goes away */
    CHECK(marks() == 0);

    me.c.hand().hold_marker((int)(SPRITE_MARKER | 5000)); /* the ground's picture */
    me.send(ask_drop(x, y));
    CHECK(Tile::at(x, y)->sprite == 5000);

    me.c.hand().hold_marker(STONE_TEMPLATE); /* an item made from the template */
    me.send(ask_drop(x, y));
    REQUIRE(Tile::at(x, y)->it != 0);
    CHECK(std::string(Item(Tile::at(x, y)->it)->name) == "stone");

    Item stone(Tile::at(x, y)->it);
    const int light = Tile::at(x + 1, y)->light;
    REQUIRE(stone.nr() == 1);
    stone->light[0] = 50;                    /* not the scenery's */
    me.c.hand().hold_marker(BLOCK_TEMPLATE); /* scenery: a picture and what it blocks */
    me.send(ask_drop(x + 1, y));
    CHECK(Tile::at(x + 1, y)->it == 0);
    CHECK(Tile::at(x + 1, y)->fsprite == 77);
    CHECK(Tile::at(x + 1, y).has(MF_MOVEBLOCK));
    CHECK(Tile::at(x + 1, y).has(MF_SIGHTBLOCK));
    CHECK(Tile::at(x + 1, y)->light == light);

    me.c.hand().hold_marker((int)(FLAG_MARKER | MF_NOMONST));
    me.send(ask_drop(MAPX, y)); /* off the map: the tile number of the next row's first */
    CHECK(marks() == 0);
}

TEST_CASE("build mode: each pentagram set down gets the number after the highest there is")
{
    BlankWorld w;
    BuildingClient me;
    constexpr int PENTAGRAM_TEMPLATE = 902;

    define_item_template(PENTAGRAM_TEMPLATE, {.name = "pentagram", .flags = IF_USE, .driver = IDR_PENTAGRAM});
    me.c->misc_action = DR_SINGLEBUILD;
    me.c.hand().hold_marker(PENTAGRAM_TEMPLATE);
    for (int n : {1, 2, 3}) {
        me.send(ask_drop((unsigned)(ARENA_X + n), ARENA_Y + 1));
        REQUIRE(Tile::at(ARENA_X + n, ARENA_Y + 1)->it != 0);
        CHECK(PentagramData(Item(Tile::at(ARENA_X + n, ARENA_Y + 1)->it)).number() == n);
    }
}

TEST_CASE("build mode: in area mode two drops are the corners, in any order, and every tile between them is set")
{
    BlankWorld w;
    BuildingClient me;
    constexpr int x1 = ARENA_X, y1 = ARENA_Y, x2 = x1 + 2, y2 = y1 + 3;
    const struct {
        int xa, ya, xb, yb;
    } corners[] = {{x1, y1, x2, y2}, {x2, y2, x1, y1}, {x1, y2, x2, y1}, {x2, y1, x1, y2}};

    me.send(ask_inv_look(0));
    for (const auto &k : corners) {
        INFO(k.xa, ",", k.ya, " to ", k.xb, ",", k.yb);
        CHECK(me.send(ask_drop(k.xa, k.ya)) ==
              "Areastart: " + std::to_string(k.xa) + "," + std::to_string(k.ya) + "\n");
        CHECK(me.c->misc_action == DR_AREABUILD2);
        CHECK(marks() == 0);
        CHECK(me.send(ask_drop(k.xb, k.yb)) ==
              "Areaend: " + std::to_string(k.xb) + "," + std::to_string(k.yb) + "\nArea: 500,500 - 502,503\n");
        CHECK(me.c->misc_action == DR_AREABUILD1); /* ready for the next area */
        CHECK(marks() == 12);
        CHECK(marked(x1, y1));
        CHECK(marked(x2, y2));

        me.send(ask_drop(k.xa, k.ya)); /* the same area again takes the flag away */
        me.send(ask_drop(k.xb, k.yb));
        CHECK(marks() == 0);
    }

    me.send(ask_drop(MAPX - 2, MAPY - 3)); /* only the part on the map */
    CHECK(has(me.send(ask_drop(65535, 65535)), "Area: 1022,1021 - 1023,1023\n"));
    CHECK(marks() == 6);

    me.send(ask_drop(0, 0)); /* from the map's first tile on */
    me.send(ask_drop(1, 2));
    CHECK(marks() == 6 + 6);
}

TEST_CASE("build mode: picking up clears the tile of its item, its picture and what they blocked")
{
    BlankWorld w;
    BuildingClient me;
    const int x = ARENA_X + 3, y = ARENA_Y + 4;
    Item lamp = make_item({.x = x, .y = y});
    const int light = Tile::at(x, y)->light;

    for (int active : {0, 1}) {
        INFO("active ", active);
        lamp->used = USE_ACTIVE;
        lamp->active = (unsigned)active;
        lamp->light[active] = 50;
        lamp->light[!active] = 7;
        Tile::at(x, y)->it = (unsigned)lamp.nr();
        Tile::at(x, y)->fsprite = 77;
        Tile::at(x, y)->flags = MF_MOVEBLOCK | MF_SIGHTBLOCK | MF_SURFACE | MF_BANK;
        Tile::at(x, y)->decor = 78;
        Tile::at(x, y)->decor_x = Tile::at(x, y)->item_y = -20;
        game().map.add_light(x, y, 50);
        REQUIRE(Tile::at(x, y)->light != light);

        me.send(ask_pickup(x, y));
        CHECK(Tile::at(x, y)->it == 0);
        CHECK(lamp->used == USE_EMPTY);
        CHECK(Tile::at(x, y)->fsprite == 0);
        CHECK(Tile::at(x, y)->decor == 0);
        CHECK(Tile::at(x, y)->decor_x == 0);
        CHECK(Tile::at(x, y)->item_y == 0);
        CHECK(Tile::at(x, y)->flags == MF_BANK);
        CHECK(Tile::at(x, y)->light == light);
        CHECK(me.c->misc_action == DR_IDLE); /* done at once, he does not walk there */
    }

    Tile::at(x, y)->fsprite = 77; /* a tile without an item too */
    me.send(ask_pickup(x, y));
    CHECK(Tile::at(x, y)->fsprite == 0);
    Tile::at(0, y)->fsprite = 77;
    me.send(ask_pickup(MAPX, y - 1)); /* off the map: that tile's number, but not that tile */
    CHECK(Tile::at(0, y)->fsprite == 77);
    me.send(ask_pickup(0, y));
    CHECK(Tile::at(0, y)->fsprite == 0);
}

TEST_CASE("build mode: leaving it brings the builder's own items back from their holder, who is gone")
{
    BlankWorld w;
    BuildingClient me;
    Character holder = make_npc({.name = "Holder", .x = ARENA_X + 3, .y = ARENA_Y});
    Item first = carry_item(holder, Carried::pack, 0), last = carry_item(holder, Carried::pack, MAXINV - 1),
         held = carry_item(holder, Carried::hand);

    me.c->player.companion = holder.nr();
    me.c.leave_build_mode();
    CHECK(me.c->item[0] == (unsigned)first.nr());
    CHECK(me.c->item[MAXINV - 1] == (unsigned)last.nr());
    CHECK(first->carried == (unsigned)me.c.nr());
    CHECK(me.c.hand().holds(held));
    CHECK(me.c->player.companion == 0);
    CHECK(holder->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X + 3, ARENA_Y)->ch == 0);
}

TEST_CASE("build mode: leaving the game ends it, and a builder whose own items nobody holds has nothing and is told so")
{
    BlankWorld w;
    BuildingClient me;
    auto gone = [&] {
        return !me.c.is_building() && !me.c->item[0] && !me.c->item[MAXINV - 1] && me.c.hand().empty();
    };
    auto build = [&] {
        me.c->flags |= CF_BUILDMODE;
        me.c->item[0] = me.c->item[MAXINV - 1] = STONE_TEMPLATE;
        me.c.hand().hold_marker(STONE_TEMPLATE);
    };

    REQUIRE(me.c->player.companion == 0);
    build();
    me.c.leave_build_mode();
    CHECK(all_told(me.ear) == "Now out of build mode.\nCould not find your item holder!\n");
    CHECK(gone());

    build();
    me.send(ask_exit());
    CHECK(gone());
}

namespace {

/* a client who may still choose his name, with a list of bad names */
struct NewUser {
    BlankWorld w;
    ClientPlayer me{{.name = "Newbie", .flags = CF_NEWUSER}};

    NewUser()
    {
        write_file("badnames.txt", "damn\nlongish\n");
        game().names.load_names();
    }
    /* asks for the name; what he is told about it */
    std::string wants(const std::string &name)
    {
        copy_text(me.c->name, "Newbie");
        copy_text(me.c->reference, "newbie");
        me.c->flags |= CF_NEWUSER;
        return me.send(ask_user_data(name, ""));
    }
    /* the name became his, and he cannot choose again */
    bool named(const std::string &name)
    {
        return me.c->name == name && me.c->reference == name && !me.c.has(CF_NEWUSER);
    }
    bool unnamed()
    {
        return std::string(me.c->name) == "Newbie" && std::string(me.c->reference) == "newbie" && me.c.has(CF_NEWUSER);
    }
};

} // namespace

TEST_CASE("the settings: a new character gets the name it asked for, with a capital first letter")
{
    NewUser u;

    for (const char *asked : {"rolf", "ROLF", "Rolf", "rOLf"}) {
        INFO(asked);
        CHECK_FALSE(has(u.wants(asked), "The name"));
        CHECK(u.named("Rolf"));
    }

    CHECK_FALSE(has(u.me.send(ask_user_data("dora", "")), "The name")); /* one that has a name keeps it */
    CHECK(u.named("Rolf"));
}

TEST_CASE("the settings: a name has 4 to 15 letters; one of 3, or of 38 and more, is not even looked at")
{
    NewUser u;
    const std::string bad = "is deemed inapropriate. Please try to choose another name.";

    CHECK_FALSE(has(u.wants("rol"), "The name"));
    CHECK(u.unnamed());
    u.wants("rolf");
    CHECK(u.named("Rolf"));
    u.wants(std::string(15, 'a'));
    CHECK(u.named("A" + std::string(14, 'a')));
    for (int len : {16, 37}) {
        INFO("length ", len);
        CHECK(has(u.wants(std::string((size_t)len, 'b')), bad));
        CHECK(u.unnamed());
    }
    CHECK_FALSE(has(u.wants(std::string(38, 'b')), "The name"));
    CHECK(u.unnamed());
}

TEST_CASE("the settings: a name with other signs than letters, a bad one or one that is taken is refused, with the "
          "reason")
{
    NewUser u;
    const std::string letters = "contains non-letters. Please choose a more normal-looking name.";
    const std::string taken = "is already in use. Please try to choose another name.";
    const std::string bad = "is deemed inapropriate. Please try to choose another name.";
    Character away = make_player({.name = "Dora", .x = ARENA_X + 5, .y = ARENA_Y});
    Character gone = make_player({.name = "Gonzo", .x = ARENA_X + 7, .y = ARENA_Y});

    away->used = USE_NONACTIVE;
    define_char_template(FIXTURE_CHAR_TEMPLATE, {.name = "Anyone"}); /* theirs: its name would be taken as well */
    define_char_template(77, {.name = "Greenling"});

    for (auto [asked, shown, why] : {std::tuple{"ro1f", "Ro1f", letters},
                                     {"rol f", "Rol f", letters},
                                     {"rolf!", "Rolf!", letters},
                                     {"self", "Self", taken},
                                     {"dora", "Dora", taken},
                                     {"gonzo", "Gonzo", taken},
                                     {"greenling", "Greenling", taken},
                                     {"GodDamnIt", "Goddamnit", bad},
                                     {"longish", "Longish", bad}}) {
        INFO(asked);
        CHECK(has(u.wants(asked),
                  std::string("The name \"") + shown + "\" you have chosen for your character " + why + "\n"));
        CHECK(u.unnamed());
    }

    gone->used = USE_EMPTY; /* the name of a character that is no more is free */
    u.wants("gonzo");
    CHECK(u.named("Gonzo"));
}

TEST_CASE("the settings: the description needs 10 characters, the name in it, no double quote, and a player who may")
{
    BlankWorld w;
    ClientPlayer me({.name = "Rolf"});
    const std::string start = "The description you entered for your character ", end = ", so it has been rejected.\n",
                      plain = "Rolf is a Mercenary. He looks somewhat nondescript.";

    for (auto [asked, why] : {std::pair{"", "is too short"},
                              {"Rolf is a", "is too short"},
                              {"Some tall man.", "does not contain your name"},
                              {"rolf is a tall man.", "does not contain your name"},
                              {"Rolf is \"tall\".", "contains a double quote"}}) {
        INFO(asked);
        CHECK(me.send(ask_user_data("", asked)) == start + why + end + "Account data received.\n");
        CHECK(std::string(me.c->description) == plain);
    }

    for (const char *asked : {"Rolf is ok", "A tall man called Rolf."}) {
        INFO(asked);
        me.c->flags &= ~CF_UPDATE;
        CHECK(me.send(ask_user_data("", asked)) == "Account data received.\n");
        CHECK(std::string(me.c->description) == asked);
        CHECK(me.c.has(CF_UPDATE));
    }

    me.c->flags |= CF_NODESC;
    CHECK(has(me.send(ask_user_data("", "A tall man called Rolf.")),
              "was blocked because you have been known to enter inappropriate descriptions"));
    CHECK(std::string(me.c->description) == plain);
}

TEST_CASE("the settings: a new character's description is checked against the name it just got")
{
    NewUser u;

    CHECK(u.me.send(ask_user_data("rolf", "Rolf is a tall man.")) == "Account data received.\n");
    CHECK(u.named("Rolf"));
    CHECK(std::string(u.me.c->description) == "Rolf is a tall man.");
}

TEST_CASE("the settings: a rejected description is replaced by one that names the race and the sex")
{
    BlankWorld w;
    ClientPlayer me({.name = "Rolf"});
    const struct {
        unsigned kindred;
        const char *text;
    } rows[] = {
            {KIN_TEMPLAR | KIN_MALE, "Rolf is a Templar. He looks somewhat nondescript."},
            {KIN_TEMPLAR | KIN_FEMALE, "Rolf is a Templar. She looks somewhat nondescript."},
            {KIN_HARAKIM | KIN_MALE, "Rolf is a Harakim. He looks somewhat nondescript."},
            {KIN_MERCENARY | KIN_MALE, "Rolf is a Mercenary. He looks somewhat nondescript."},
            {KIN_SEYAN_DU | KIN_MALE, "Rolf is a Seyan'Du. He looks somewhat nondescript."},
            {KIN_ARCHHARAKIM | KIN_MALE, "Rolf is an Arch Harakim. He looks somewhat nondescript."},
            {KIN_ARCHTEMPLAR | KIN_MALE, "Rolf is an Arch Templar. He looks somewhat nondescript."},
            {KIN_WARRIOR | KIN_MALE, "Rolf is a Warrior. He looks somewhat nondescript."},
            {KIN_SORCERER | KIN_MALE, "Rolf is a Sorcerer. He looks somewhat nondescript."},
            {KIN_MALE, "Rolf is a strange figure. He looks somewhat nondescript."},
    };

    for (const auto &r : rows) {
        INFO(r.text);
        me.c->kindred = (int)r.kindred;
        me.send(ask_user_data("", ""));
        CHECK(std::string(me.c->description) == r.text);
    }
}

TEST_CASE("the settings: a description of up to 156 characters is kept whole, and nothing of the one before it")
{
    BlankWorld w;
    ClientPlayer me({.name = "Rolf"});

    for (size_t len : {156u, 77u, 78u, 79u, 10u}) { /* it is kept in two halves of 78 */
        INFO("length ", len);
        std::string text = "Rolf ";
        while (text.size() < len) {
            text += (char)('a' + text.size() % 26);
        }
        me.send(ask_user_data("", text));
        CHECK(std::string(me.c->description) == text);
    }
}

TEST_CASE("chat: a line is heard around, up to 119 characters of it; one that starts with # is a command")
{
    BlankWorld w;
    ClientPlayer me({.name = "Ann"}), other({.name = "Bob", .x = ARENA_X + 2, .y = ARENA_Y}, MAXPLAYER - 2);

    CHECK(me.send(ask_say("hello")) == "Ann: \"hello\"\n");
    CHECK(all_told(other.ear) == "Ann: \"hello\"\n");
    for (size_t len : {119u, 120u}) {
        INFO("length ", len);
        me.send(ask_say(std::string(len, 'x')));
        CHECK(all_told(other.ear) == "Ann: \"" + std::string(119, 'x') + "\"\n");
    }
    CHECK(has(me.send(ask_say("#nosuch")), "Unknown command #nosuch"));
    CHECK(all_told(other.ear).empty());
}

namespace {

/* the reasons the client was told to leave, in order */
std::vector<int> exits(const std::vector<merc_Envelope> &all)
{
    std::vector<int> v;

    for (const merc_Envelope &e : all) {
        if (e.which_body == merc_Envelope_login_result_tag) {
            v.push_back((int)e.body.login_result.exit_reason);
        }
    }
    return v;
}

/* a player with 100 hitpoints who leaves by F12, and one who sees it */
struct Leaving {
    BlankWorld w;
    ClientPlayer me{{.name = "Ann", .hp = 100}}, other{{.name = "Bob", .x = ARENA_X + 1, .y = ARENA_Y}, MAXPLAYER - 2};
    std::string text;
    std::vector<int> reasons;

    void leave()
    {
        std::vector<merc_Envelope> got = me.answers(ask_exit());

        text = text_of(got);
        reasons = exits(got);
    }
};

} // namespace

TEST_CASE("leaving by F12: the player is out of the game, stunned or not, and those around hear of it")
{
    for (int stunned : {0, 1}) {
        INFO("stunned ", stunned);
        Leaving t;

        t.me.c->stunned = stunned;
        t.me.c->tox = ARENA_X - 1; /* on his way to the next tile */
        Tile::at(ARENA_X - 1, ARENA_Y)->to_ch = (unsigned)t.me.c.nr();
        t.leave();
        CHECK(t.reasons == std::vector<int>{LO_EXIT});
        CHECK(t.me.ear.c.state == LoginState::exit);
        CHECK(t.me.c->used == USE_NONACTIVE);
        CHECK(t.me.c->connection == 0);
        CHECK(Tile::at(ARENA_X, ARENA_Y)->ch == 0);
        CHECK(Tile::at(ARENA_X - 1, ARENA_Y)->to_ch == 0);
        CHECK(has(all_told(t.other.ear), "Ann left the game without saying goodbye and was punished by the gods."));
    }
}

TEST_CASE("leaving by F12: a demon takes 80 percent of the hitpoints, a tenth of the purse and the money in the hand")
{
    Leaving t;

    t.me.c->gold = 1234;
    t.me.c.hand().hold_money(50);
    t.leave();
    CHECK(has(t.text, "You are being punished for leaving the game without entering a tavern:\n"));
    CHECK(has(t.text, "You have been hit by a demon. You lost 80 HP.\n"));
    CHECK(has(t.text, "A demon grabs your purse and removes 1G, 23S.\n"));
    CHECK(has(t.text, "The demon also takes the money in your hand.\n"));
    CHECK_FALSE(has(t.text, "killed"));
    CHECK(t.me.c->a_hp == 20000);
    CHECK(t.me.c->gold == 1234 - 123);
    CHECK(t.me.c.hand().empty());
}

TEST_CASE("leaving by F12: of less than 10 silver nothing is taken, and an item in the hand stays")
{
    Leaving t;
    Item held = carry_item(t.me.c, Carried::hand);

    t.me.c->gold = 9;
    t.leave();
    CHECK_FALSE(has(t.text, "purse"));
    CHECK_FALSE(has(t.text, "money"));
    CHECK(t.me.c->gold == 9);
    CHECK(t.me.c.hand().holds(held));
}

TEST_CASE("leaving by F12: the demon's blow kills who has less than half a hitpoint left after it")
{
    for (int left : {500, 499}) {
        INFO("left ", left);
        Leaving t;
        const bool dies = left < 500;
        int bodies = 0;

        t.me.c->a_hp = 80000 + left;
        t.leave();
        for (Character co : Character::all()) {
            bodies += co.is_body() && co->corpse.owner == t.me.c.nr();
        }
        CHECK(has(t.text, "The demon killed you.\n") == dies);
        CHECK(bodies == dies);
        CHECK(t.reasons == std::vector<int>{LO_EXIT});
        CHECK(t.me.c->used == USE_NONACTIVE);
    }
}

TEST_CASE("idling: a minute without a sign of the connection, or a quarter of an hour without activity, ends the game")
{
    const struct {
        const char *name;
        int connection, activity; /* ticks since */
        bool out;
    } rows[] = {
            {"both at their limit", minutes(1), minutes(15), false},
            {"the connection past it", minutes(1) + 1, 0, true},
            {"the player past it", 0, minutes(15) + 1, true},
            {"both past it", minutes(1) + 1, minutes(15) + 1, true},
    };

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        BlankWorld w;
        ClientPlayer me;

        globals()->ticker = 100000;
        me.ear.c.lasttick = 100000u - (unsigned)r.connection;
        me.ear.c.lasttick2 = 100000u - (unsigned)r.activity;
        game().login.check_idle(me.ear.c);
        CHECK(exits(messages(me.ear)) == (r.out ? std::vector<int>{LO_IDLE} : std::vector<int>{})); /* told once */
        CHECK((me.ear.c.state == LoginState::exit) == r.out);
        CHECK((me.c->used == USE_NONACTIVE) == r.out);
    }
}
