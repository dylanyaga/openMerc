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
 * A player in the game whose client sends messages (move there, take this, ...),
 * on a blank world, and who hears what he is told.
 */
#ifndef OPENMERC_TESTS_CLIENT_PLAYER_H
#define OPENMERC_TESTS_CLIENT_PLAYER_H

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "fixture.h"

/* a message of the client: ask(merc_Envelope_move_tag, [](auto &b) { b.move = {x, y}; }) */
template <class Fill> merc_Envelope ask(pb_size_t tag, Fill fill)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = tag;
    fill(e.body);
    return e;
}

inline merc_Envelope ask_move(unsigned x, unsigned y)
{
    return ask(merc_Envelope_move_tag, [&](auto &b) { b.move = {x, y}; });
}
inline merc_Envelope ask_pickup(unsigned x, unsigned y)
{
    return ask(merc_Envelope_pickup_tag, [&](auto &b) { b.pickup = {x, y}; });
}
inline merc_Envelope ask_drop(unsigned x, unsigned y)
{
    return ask(merc_Envelope_drop_tag, [&](auto &b) { b.drop = {x, y}; });
}
inline merc_Envelope ask_use(unsigned x, unsigned y)
{
    return ask(merc_Envelope_use_tag, [&](auto &b) { b.use = {x, y}; });
}
inline merc_Envelope ask_turn(unsigned x, unsigned y)
{
    return ask(merc_Envelope_turn_tag, [&](auto &b) { b.turn = {x, y}; });
}
inline merc_Envelope ask_look_item(unsigned x, unsigned y)
{
    return ask(merc_Envelope_look_item_tag, [&](auto &b) { b.look_item = {x, y}; });
}
inline merc_Envelope ask_attack(int cn)
{
    return ask(merc_Envelope_attack_tag, [&](auto &b) { b.attack.cn = (unsigned)cn; });
}
inline merc_Envelope ask_give(int cn)
{
    return ask(merc_Envelope_give_tag, [&](auto &b) { b.give.cn = (unsigned)cn; });
}
inline merc_Envelope ask_look(unsigned cn, bool depot = false)
{
    return ask(merc_Envelope_look_tag, [&](auto &b) { b.look = {cn, depot, false}; });
}
/* the client asks again what the shop it has open holds */
inline merc_Envelope ask_shop_again(unsigned cn)
{
    return ask(merc_Envelope_look_tag, [&](auto &b) { b.look = {cn, false, true}; });
}
inline merc_Envelope ask_auto_look(unsigned cn, bool depot = false)
{
    return ask(merc_Envelope_auto_look_tag, [&](auto &b) { b.auto_look = {cn, depot}; });
}
inline merc_Envelope ask_mode(int speed)
{
    return ask(merc_Envelope_mode_tag, [&](auto &b) { b.mode.speed = (unsigned)speed; });
}
inline merc_Envelope ask_reset()
{
    return ask(merc_Envelope_reset_tag, [](auto &) {});
}
inline merc_Envelope ask_exit()
{
    return ask(merc_Envelope_exit_tag, [](auto &) {});
}
inline merc_Envelope ask_tick_reply(unsigned ticker)
{
    return ask(merc_Envelope_tick_reply_tag, [&](auto &b) { b.tick_reply.ticker = ticker; });
}
inline merc_Envelope ask_inv(int action, int slot, int cn = 0)
{
    return ask(merc_Envelope_inv_tag, [&](auto &b) { b.inv = {(unsigned)action, (unsigned)slot, (unsigned)cn}; });
}
inline merc_Envelope ask_inv_look(int slot)
{
    return ask(merc_Envelope_inv_look_tag, [&](auto &b) { b.inv_look.slot = (unsigned)slot; });
}
inline merc_Envelope ask_shop(unsigned cn, bool depot, int slot)
{
    return ask(merc_Envelope_shop_tag, [&](auto &b) { b.shop = {cn, depot, (unsigned)slot}; });
}
/* action = any number, as a client can send it: one the enum does not name is written as bytes, for it must not be held
   in the enum's type (sent_value reads it back the same way); choice counts from 0; npc 0 = in his log */
inline merc_Envelope ask_quest(int action, int quest, int npc = 0, int choice = 0)
{
    return ask(merc_Envelope_quest_act_tag, [&](auto &b) {
        static_assert(sizeof(b.quest_act.action) == sizeof(action));
        b.quest_act = {merc_QuestAct_Action_READ, (unsigned)quest, (unsigned)npc, (unsigned)choice};
        memcpy(&b.quest_act.action, &action, sizeof(action));
    });
}
inline merc_Envelope ask_stat(int which, int times)
{
    return ask(merc_Envelope_stat_tag, [&](auto &b) { b.stat = {(unsigned)which, (unsigned)times}; });
}
inline merc_Envelope ask_skill(int skill, int cn)
{
    return ask(merc_Envelope_skill_tag, [&](auto &b) { b.skill = {(unsigned)skill, (unsigned)cn}; });
}
inline merc_Envelope ask_describe(merc_Describe_Place place, unsigned slot)
{
    return ask(merc_Envelope_describe_tag, [&](auto &b) {
        b.describe.place = place;
        b.describe.slot = slot;
    });
}
inline merc_Envelope ask_say(const std::string &text)
{
    return ask(merc_Envelope_say_tag, [&](auto &b) { snprintf(b.say.text, sizeof(b.say.text), "%s", text.c_str()); });
}
inline merc_Envelope ask_user_data(const std::string &name, const std::string &description)
{
    return ask(merc_Envelope_user_data_tag, [&](auto &b) {
        snprintf(b.user_data.name, sizeof(b.user_data.name), "%s", name.c_str());
        snprintf(b.user_data.description, sizeof(b.user_data.description), "%s", description.c_str());
    });
}

/* a player whose connection is in the game */
struct ClientPlayer {
    Listener ear;
    Character c;

    explicit ClientPlayer(const CharSpec &spec = {}, int slot = MAXPLAYER - 1) : ear(slot), c(make_player(spec))
    {
        ear.attach(c.nr());
        ear.c.state = LoginState::normal;
        messages(ear);
    }
    /* the message arrives; what he is told */
    std::string send(const merc_Envelope &e)
    {
        run_envelope(ear.c, e);
        return all_told(ear);
    }
    /* the message arrives; everything his client is sent */
    std::vector<merc_Envelope> answers(const merc_Envelope &e)
    {
        run_envelope(ear.c, e);
        return messages(ear);
    }
};

/* the first message of this kind among them, null for none */
inline const merc_Envelope *find_message(const std::vector<merc_Envelope> &all, pb_size_t tag)
{
    const auto at = std::find_if(all.begin(), all.end(), [tag](const auto &e) { return e.which_body == tag; });

    return at == all.end() ? nullptr : &*at;
}

/* the log lines among what a client was sent, as one text */
inline std::string text_of(const std::vector<merc_Envelope> &all)
{
    std::string s;

    for (const merc_Envelope &e : all) {
        if (e.which_body == merc_Envelope_log_tag) {
            s += e.body.log.text;
        }
    }
    return s;
}

#endif
