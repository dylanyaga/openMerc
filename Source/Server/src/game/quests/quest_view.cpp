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
 * The quests on a player's screen (quest_view.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_net.h"
#include "net/connection.h"
#include "game/quests/quest_gifts.h"
#include "game/quests/quest_goals.h"
#include "game/quests/quest_rules.h"
#include "game/quests/quest_view.h"
#include "game/quests/quests.h"
#include "Common/proto_text.h"

#include <algorithm>

namespace {

struct QuestHere {
    const Quest *quest;
    merc_QuestMark mark;
};

/* what an NPC has for the player, by the quests' numbers */
std::vector<QuestHere> quests_here(Character player, Character npc)
{
    std::vector<QuestHere> out;

    for (int number : game().quests->book.of_npc(npc->temp)) {
        const Quest &q = *game().quests->book.find(number);
        const merc_QuestMark mark = PlayerQuest(player, q).at(npc->temp);

        if (mark != merc_QuestMark_QUEST_NONE) {
            out.push_back({&q, mark});
        }
    }
    return out;
}

template <size_t N> pb_size_t put_lines(merc_QuestLine (&out)[N], Character player, const Quest &q)
{
    const PlayerQuest pq(player, q);
    const size_t count = std::min(N, q.objectives.size());

    for (size_t n = 0; n < count; n++) {
        put_text(out[n].text, q.objectives[n].text.c_str());
        out[n].have = (uint32_t)pq.have(n);
        out[n].need = (uint32_t)q.objectives[n].count;
        if (const auto item = goal_rules(q.objectives[n].goal).item; item && item(q.objectives[n])) {
            out[n].sprite = (uint32_t)ItemTemplate(item(q.objectives[n]))->sprite[0];
        }
    }
    return (pb_size_t)count;
}

/* shop: he is asked first whether he came for the quests at all */
void send_list(Character player, Character npc, const std::vector<QuestHere> &here, bool shop = false)
{
    merc_Envelope e = merc_Envelope_init_zero;
    merc_QuestList &l = e.body.quest_list;

    e.which_body = merc_Envelope_quest_list_tag;
    l.cn = (uint32_t)npc.nr();
    put_text(l.npc, npc->name);
    l.shop = shop;
    for (const QuestHere &h : here) {
        if (l.row_count == sizeof(l.row) / sizeof(l.row[0])) {
            break;
        }
        merc_QuestListRow &row = l.row[l.row_count++];

        row.quest = (uint32_t)h.quest->number;
        put_text(row.title, h.quest->title.c_str());
        row.rank = (uint32_t)h.quest->rank;
        row.mark = h.mark;
    }
    xsend_message(player->connection, e);
}

void send_gifts(Character player, const Quest &q)
{
    merc_Envelope e = merc_Envelope_init_zero;
    merc_QuestGifts &g = e.body.quest_gifts;

    e.which_body = merc_Envelope_quest_gifts_tag;
    g.quest = (uint32_t)q.number;
    for (const std::vector<QuestReward> *list : {&q.rewards, &q.choice}) {
        for (const QuestReward &r : *list) {
            if (list == &q.rewards && r.gift == QuestGift::skill && !skill_taught(player, r)) {
                continue; /* he knows it, he gets the rest */
            }
            merc_QuestGift &out = g.gift[g.gift_count++];

            out = merc_QuestGift_init_zero;
            gift_rules(r.gift).show(player, r, out);
            out.choice = list == &q.choice;
            if (g.gift_count == sizeof(g.gift) / sizeof(g.gift[0])) {
                xsend_message(player->connection, e);
                g.gift_count = 0;
            }
        }
    }
    if (g.gift_count) {
        xsend_message(player->connection, e);
    }
}

void send_text(Character player, const Quest &q, const std::string &text)
{
    merc_Envelope e = merc_Envelope_init_zero;
    merc_QuestText &t = e.body.quest_text;
    constexpr size_t piece = sizeof(t.text) - 1;
    size_t from = 0;

    e.which_body = merc_Envelope_quest_text_tag;
    t.quest = (uint32_t)q.number;
    do {
        put_text(t.text, text.substr(from, piece).c_str());
        from += piece;
        t.more = from < text.size();
        xsend_message(player->connection, e);
    } while (t.more);
}

/* npc: who he reads it at, none = in his log */
void send_page(Character player, Character npc, const Quest &q)
{
    merc_Envelope e = merc_Envelope_init_zero;
    merc_QuestPage &p = e.body.quest_page;
    const PlayerQuest pq(player, q);

    e.which_body = merc_Envelope_quest_page_tag;
    p.quest = (uint32_t)q.number;
    p.cn = (uint32_t)npc.nr();
    put_text(p.npc, npc ? npc->name : CharTemplate(q.ender)->name);
    put_text(p.title, q.title.c_str());
    p.rank = (uint32_t)q.rank;
    p.mark = npc ? pq.at(npc->temp) : pq.ready() ? merc_QuestMark_QUEST_READY : merc_QuestMark_QUEST_UNDERWAY;
    p.line_count = put_lines(p.line, player, q);
    xsend_message(player->connection, e);
    send_gifts(player, q);

    const bool offer = !npc || pq.is_trade() || p.mark == merc_QuestMark_QUEST_OFFERED ||
                       p.mark == merc_QuestMark_QUEST_OFFERED_AGAIN;
    const std::string &told = offer                                  ? q.offer
                              : p.mark == merc_QuestMark_QUEST_READY ? q.done
                              : q.underway.empty()                   ? q.offer
                                                                     : q.underway;
    send_text(player, q, told);
}

/* the window opens at this NPC (none: it is closed): one on his rounds stands still for a while, so that it can be read */
void window_at(Character player, Character npc)
{
    game().net.connection(player->connection).quest_npc = npc.nr();
    if (npc) {
        npc->npc.rest_time = globals()->ticker + minutes(1);
        npc.stop_walking();
    }
}

/* the window at this NPC: one quest is read at once, several are a list, none closes it */
void show_here(Character player, Character npc, const std::vector<QuestHere> &here)
{
    window_at(player, here.empty() ? Character() : npc);
    if (here.size() == 1) {
        send_page(player, npc, *here[0].quest);
    } else {
        send_list(player, npc, here);
    }
}

/* after something was done here: on to what can be done at once (the next quest of a chain); one he is still busy with
   does not hold him */
void show_next(Character player, Character npc)
{
    std::vector<QuestHere> here = quests_here(player, npc);

    if (std::all_of(here.begin(), here.end(),
                    [](const QuestHere &h) { return h.mark == merc_QuestMark_QUEST_UNDERWAY; })) {
        here.clear();
    }
    show_here(player, npc, here);
}

/* what an action at an NPC or in the log is about; quest nullptr = the client asks for what is not there */
struct Asked {
    const Quest *quest = nullptr;
    Character npc;
};

Asked asked_for(Character player, const merc_QuestAct &act)
{
    const Quest *q = act.quest <= (uint32_t)QUEST_NUMBER_MAX ? game().quests->book.find((int)act.quest) : nullptr;
    const Character npc = act.cn < (uint32_t)MAXCHARS ? Character((int)act.cn) : Character();

    if (!q) {
        return {};
    }
    if (!npc) { /* in the log: only what is in it */
        return PlayerQuest(player, *q).underway() ? Asked{q, npc} : Asked{};
    }
    if (!quest_near(player, npc) || PlayerQuest(player, *q).at(npc->temp) == merc_QuestMark_QUEST_NONE) {
        return {};
    }
    return {q, npc};
}

/* he talks to it: what it has for him then */
std::vector<QuestHere> talk_to(Character player, Character npc)
{
    if (!player.is_player() || !quest_near(player, npc)) {
        return {};
    }
    quest_talk(player, npc); /* first: the quest may be ready with it, and end here */
    return quests_here(player, npc);
}

/* he was asked, and wants to see what it sells */
void open_shop(Character player, const merc_QuestAct &act)
{
    const Character merchant = act.cn < (uint32_t)MAXCHARS ? Character((int)act.cn) : Character();

    if (merchant && merchant.has(CF_MERCHANT) && !merchant.is_body() && player.can_talk_to(merchant)) {
        window_at(player, Character());
        player.look_at(merchant, 0, 0, 1);
    }
}

} // namespace

void send_close(Character player, Character npc)
{
    send_list(player, npc, {});
}

bool talk_about_quests(Character player, Character npc)
{
    const std::vector<QuestHere> here = talk_to(player, npc);

    if (here.empty()) {
        return false;
    }
    show_here(player, npc, here);
    return true;
}

bool ask_shop_or_quests(Character player, Character merchant)
{
    const std::vector<QuestHere> here = talk_to(player, merchant);

    if (here.empty()) {
        return false;
    }
    window_at(player, merchant);
    send_list(player, merchant, here, true);
    return true;
}

bool quest_wants(Character player, Character npc, int item_template)
{
    if (!player.is_player()) {
        return false;
    }
    for (const QuestHere &h : quests_here(player, npc)) {
        for (const QuestObjective &o : h.quest->objectives) {
            if (goal_rules(o.goal).item && o.item == item_template) {
                show_here(player, npc, {h});
                return true;
            }
        }
    }
    return false;
}

void quest_act(Character player, const merc_QuestAct &act)
{
    if (sent_value(act.action) == merc_QuestAct_Action_SHOP) {
        open_shop(player, act);
        return;
    }
    const Asked asked = asked_for(player, act);

    if (!asked.quest) {
        return;
    }
    const PlayerQuest pq(player, *asked.quest);
    const char *why_not = nullptr;

    switch (sent_value(act.action)) {
    case merc_QuestAct_Action_READ:
        if (asked.npc) {
            window_at(player, asked.npc);
        }
        send_page(player, asked.npc, *asked.quest);
        return;
    case merc_QuestAct_Action_ABANDON:
        why_not = pq.abandon();
        break;
    case merc_QuestAct_Action_ACCEPT:
        why_not = asked.npc ? pq.accept() : "";
        break;
    case merc_QuestAct_Action_COMPLETE:
        why_not = asked.npc && asked.npc->temp == asked.quest->ender ? pq.complete(act.choice) : "";
        break;
    default:
        return;
    }
    if (why_not) {
        if (*why_not) {
            player.log(0, "%s\n", why_not);
        }
    } else if (asked.npc) {
        show_next(player, asked.npc);
    }
}

void sync_quests(Connection &c)
{
    const Character player((int)c.usnr);
    std::vector<QuestShown> now;

    if (c.quest_npc && !quest_near(player, Character(c.quest_npc))) {
        send_close(player, Character(c.quest_npc));
        c.quest_npc = 0;
    }
    if (player.is_player()) {
        quest_place(player);
        for (const QuestState &s : game().quests->log.of(player)) {
            const Quest *q = s.underway ? game().quests->book.find(s.quest) : nullptr;

            if (q) {
                const PlayerQuest pq(player, *q);
                QuestShown shown{.quest = s.quest, .edition = game().quests->edition, .ready = pq.ready()};

                for (size_t n = 0; n < q->objectives.size(); n++) {
                    shown.have.push_back(pq.have(n));
                }
                now.push_back(std::move(shown));
            }
        }
    }
    if (now == c.quests_shown) {
        return;
    }
    const auto send = [&player](int quest, bool gone, bool ready) {
        const Quest *q = game().quests->book.find(quest);
        merc_Envelope e = merc_Envelope_init_zero;
        merc_QuestLogEntry &out = e.body.quest_log_entry;

        e.which_body = merc_Envelope_quest_log_entry_tag;
        out.quest = (uint32_t)quest;
        out.gone = gone;
        if (!gone && q) {
            put_text(out.title, q->title.c_str());
            out.rank = (uint32_t)q->rank;
            out.ready = ready;
            out.line_count = put_lines(out.line, player, *q);
        }
        xsend_message(player->connection, e);
    };
    for (const QuestShown &was : c.quests_shown) {
        if (std::none_of(now.begin(), now.end(), [&was](const QuestShown &s) { return s.quest == was.quest; })) {
            send(was.quest, true, false);
        }
    }
    for (const QuestShown &s : now) {
        if (std::find(c.quests_shown.begin(), c.quests_shown.end(), s) == c.quests_shown.end()) {
            send(s.quest, false, s.ready);
        }
    }
    c.quests_shown = std::move(now);
}
