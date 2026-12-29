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
 * Quests in play (game/quests/): what an NPC offers whom, taking, doing and completing them, what the player is shown,
 * and the log his client is told of.
 */
#include "testutil.h"

#include <algorithm>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/entity.h"
#include "core/helper.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "game/quests/quest_gifts.h"
#include "game/characters/shop.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "game/quests/quest_goals.h"
#include "game/quests/quest_items.h"
#include "game/quests/quest_rules.h"
#include "game/quests/quest_view.h"
#include "game/npc/conversation.h"
#include "game/quests/quests.h"
#include "game/world/area.h"

#include "fixture.h"
#include "client_player.h"

namespace {

constexpr int GIVER = 1500, OTHER = 1501, RAT_KIND = 1600, RAT_PLACED = 1601; /* character templates */
constexpr int CHEESE = 1700, HAT = 1701, SCROLL = 1702, TAIL = 1703;          /* item templates */

/* a player beside an NPC that gives quests, another NPC, and the things and creatures the quests are about */
struct QuestWorldRig {
    BlankWorld w;
    ClientPlayer me{{.name = "Ann"}};
    Character giver, other;

    QuestWorldRig()
    {
        define_char_template(RAT_KIND, {.name = "Rat"});
        define_char_template(RAT_PLACED, {.name = "Fat Rat"});
        CharTemplate(RAT_PLACED)->temp = RAT_KIND;
        define_char_template(GIVER, {.name = "Jamil"});
        define_char_template(OTHER, {.name = "Inga"});
        define_item_template(CHEESE, {.name = "Cheese", .sprite = 76});
        define_item_template(HAT, {.name = "Hat", .sprite = 77});
        define_item_template(SCROLL, {.name = "Scroll", .sprite = 78});
        define_item_template(TAIL, {.name = "Tail", .driver = IDR_QUESTITEM, .sprite = 79});
        giver = npc("Jamil", GIVER, 1);
        other = npc("Inga", OTHER, 2);
    }
    Character npc(const char *name, int temp, int dx, int dy = 0)
    {
        Character c = make_npc({.name = name, .x = ARENA_X + dx, .y = ARENA_Y + dy});

        c->temp = (unsigned short)temp;
        return c;
    }
    void quests(std::vector<Quest> list)
    {
        game().quests->book = QuestBook(std::move(list));
    }
    Item cheese(Carried where = Carried::pack, int slot = 0)
    {
        Item it = carry_item(me.c, where, slot, {.name = "Cheese"});

        it->temp = CHEESE;
        return it;
    }
    int died = 0; /* each dies on a tile of its own: a body lies there for a while */

    Character kill(int temp, int dx = 3)
    {
        return kill_by(me.c, temp, dx);
    }
    /* what lies there then */
    Character kill_by(Character killer, int temp, int dx = 3)
    {
        const Character victim = npc("Rat", temp, dx, ++died);

        victim.die(killer);
        return victim;
    }
    const QuestState *state(int quest)
    {
        return game().quests->log.find(me.c, quest);
    }
    bool underway(int quest)
    {
        const QuestState *s = state(quest);
        return s && s->underway;
    }
    std::vector<merc_Envelope> accept(int quest)
    {
        return me.answers(ask_quest(merc_QuestAct_Action_ACCEPT, quest, giver.nr()));
    }
    std::vector<merc_Envelope> complete(int quest, int choice = 0)
    {
        return me.answers(ask_quest(merc_QuestAct_Action_COMPLETE, quest, giver.nr(), choice));
    }
    merc_QuestMark mark()
    {
        return quest_mark(me.c, giver);
    }
};

Quest kill_rats(int number = 1, int count = 2)
{
    Quest q;

    q.number = number;
    q.title = "Rats";
    q.giver = q.ender = GIVER;
    q.offer = "Kill them.";
    q.underway = "Still there.";
    q.done = "Thanks.";
    q.objectives = {{.goal = QuestGoal::kill, .text = "Rats killed", .count = count, .kinds = {RAT_KIND}}};
    q.rewards = {{QuestGift::exp, 0, 60}};
    return q;
}

Quest bring_cheese(int number = 1, int count = 1)
{
    Quest q = kill_rats(number);

    q.title = "Cheese";
    q.objectives = {{.goal = QuestGoal::bring, .text = "Cheese", .count = count, .item = CHEESE}};
    return q;
}

Quest collect_tails(int number = 1, int count = 1)
{
    Quest q = kill_rats(number);

    q.title = "Tails";
    q.objectives = {{.goal = QuestGoal::collect, .text = "Tails", .count = count, .item = TAIL, .kinds = {RAT_KIND}}};
    return q;
}

/* the quest items in a backpack or a body that are this player's */
std::vector<Item> tails_of(Character holder, Character owner)
{
    std::vector<Item> out;

    for (auto [slot, it] : holder.inventory()) {
        if (it.is_quest_item() && QuestItemData(it).owner() == owner.nr()) {
            out.push_back(it);
        }
    }
    return out;
}

int slot_of(Character holder, Item it)
{
    int at = -1;

    for (auto [slot, other] : holder.inventory()) {
        at = other.nr() == it.nr() ? slot : at;
    }
    return at;
}

void join(Character a, Character b)
{
    a->player.group_members[0] = b.nr();
    b->player.group_members[0] = a.nr();
}

void stand_by(Character c, Character where)
{
    c->x = where->x;
    c->y = (short)(where->y + 1);
}

/* the quest's text in the messages, its pieces put together */
std::string quest_text(const std::vector<merc_Envelope> &all)
{
    std::string s;

    for (const merc_Envelope &e : all) {
        if (e.which_body == merc_Envelope_quest_text_tag) {
            s += e.body.quest_text.text;
        }
    }
    return s;
}

int free_slots(Character c)
{
    int n = 0;

    for (int slot = 0; slot < MAXINV; slot++) {
        n += !c->item[slot];
    }
    return n;
}

} // namespace

TEST_CASE("quests: the mark over an NPC goes from offered to under way to ready to nothing")
{
    QuestWorldRig r;

    r.quests({kill_rats()});
    CHECK(r.mark() == merc_QuestMark_QUEST_OFFERED);
    CHECK(quest_mark(r.me.c, r.other) == merc_QuestMark_QUEST_NONE);
    CHECK(quest_mark(r.giver, r.giver) == merc_QuestMark_QUEST_NONE); /* an NPC has no quests */
    r.accept(1);
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    r.kill(RAT_KIND);
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    r.kill(RAT_KIND);
    CHECK(r.mark() == merc_QuestMark_QUEST_READY);
    r.complete(1);
    CHECK(r.mark() == merc_QuestMark_QUEST_NONE);
}

TEST_CASE("quests: one that ends with another NPC is marked there")
{
    QuestWorldRig r;
    Quest q = kill_rats(1, 1);

    q.ender = OTHER;
    r.quests({q});
    CHECK(quest_mark(r.me.c, r.other) == merc_QuestMark_QUEST_NONE);
    r.accept(1);
    CHECK(r.mark() == merc_QuestMark_QUEST_NONE);
    CHECK(quest_mark(r.me.c, r.other) == merc_QuestMark_QUEST_UNDERWAY);
    r.kill(RAT_KIND);
    r.complete(1); /* the giver can't take it back */
    CHECK(r.underway(1));
    r.me.answers(ask_quest(merc_QuestAct_Action_COMPLETE, 1, r.other.nr()));
    CHECK_FALSE(r.underway(1));
    CHECK(r.state(1)->times_done == 1);
}

TEST_CASE("quests: of several quests the most pressing one is the mark")
{
    QuestWorldRig r;
    Quest again = bring_cheese(3);

    again.repeat = QuestRepeat::always;
    r.quests({kill_rats(1, 1), kill_rats(2), again});
    CHECK(r.mark() == merc_QuestMark_QUEST_OFFERED);
    r.accept(1);
    r.accept(2);
    CHECK(r.mark() == merc_QuestMark_QUEST_OFFERED_AGAIN);
    r.accept(3);
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    r.kill(RAT_KIND);
    CHECK(r.mark() == merc_QuestMark_QUEST_READY);
}

TEST_CASE("quests: one far below the player's rank still has its mark")
{
    QuestWorldRig r;
    Quest q = kill_rats();

    q.rank = 1;
    r.quests({q});
    r.me.c->points_tot = Ranks::start[20];
    REQUIRE(r.me.c.rank() > 15);
    CHECK(r.mark() == merc_QuestMark_QUEST_OFFERED);
}

TEST_CASE("quests: who may take one: the least rank, the quests before it, the quests that rule it out")
{
    QuestWorldRig r;
    Quest ranked = kill_rats(1), second = kill_rats(2), either = kill_rats(3), before = kill_rats(4, 1);

    ranked.least_rank = 2;
    second.after = {4};
    either.not_with = {4};
    r.quests({ranked, second, either, before});
    const auto offered = [&r](int q) {
        return PlayerQuest(r.me.c, *game().quests->book.find(q)).offered();
    };

    CHECK_FALSE(offered(1));
    r.accept(1); /* a client may ask for anything */
    CHECK_FALSE(r.underway(1));
    r.me.c->points_tot = Ranks::start[1];
    CHECK(offered(1));

    CHECK_FALSE(offered(2));
    CHECK(offered(3));
    r.accept(4);
    CHECK_FALSE(offered(2)); /* taken is not done */
    CHECK_FALSE(offered(3));
    CHECK_FALSE(offered(4)); /* he has it */
    r.kill(RAT_KIND);
    r.complete(4);
    CHECK(offered(2));
    CHECK_FALSE(offered(3));
    CHECK_FALSE(offered(4)); /* once is all */
}

TEST_CASE("quests: how often one can be done")
{
    QuestWorldRig r;
    Quest always = bring_cheese(1), daily = bring_cheese(2);

    always.repeat = QuestRepeat::always;
    daily.repeat = QuestRepeat::hours;
    daily.repeat_hours = 20;
    r.quests({always, daily});
    for (int q : {1, 2}) {
        r.accept(q);
        r.cheese();
        r.complete(q);
        REQUIRE(r.state(q)->times_done == 1);
    }
    const auto offered = [&r](int q) {
        return PlayerQuest(r.me.c, *game().quests->book.find(q)).offered();
    };

    CHECK(offered(1));
    CHECK_FALSE(offered(2));
    game().quests->log.entry(r.me.c, 2).last_done -= 20 * 3600 - 60;
    CHECK_FALSE(offered(2));
    game().quests->log.entry(r.me.c, 2).last_done -= 60;
    CHECK(offered(2));
    r.accept(1);
    r.cheese();
    r.complete(1);
    CHECK(r.state(1)->times_done == 2);
}

TEST_CASE("quests: looking at an NPC opens its one quest, or a list of several, and tells who is far away nothing")
{
    QuestWorldRig r;
    std::vector<merc_Envelope> got;

    got = r.me.answers(ask_look(r.giver.nr())); /* it has none */
    CHECK(find_message(got, merc_Envelope_look_at_tag));
    CHECK_FALSE(find_message(got, merc_Envelope_quest_list_tag));

    Quest q = kill_rats();
    q.objectives.push_back({.goal = QuestGoal::bring, .text = "Cheese", .count = 1, .item = CHEESE});
    q.rank = 2;
    q.rewards = {{QuestGift::exp, 0, 60}, {QuestGift::gold, 0, 250}, {QuestGift::item, HAT, 2}};
    q.choice = {{QuestGift::item, SCROLL, 1}, {QuestGift::skill, SK_BARTER, 0}};
    r.quests({q});
    got = r.me.answers(ask_look(r.giver.nr()));
    const merc_Envelope *e = find_message(got, merc_Envelope_quest_page_tag);
    REQUIRE(e);
    const merc_QuestPage &page = e->body.quest_page;
    CHECK(page.quest == 1);
    CHECK(page.cn == (unsigned)r.giver.nr());
    CHECK(std::string(page.npc) == "Jamil");
    CHECK(std::string(page.title) == "Rats");
    CHECK(page.rank == 2);
    CHECK(page.mark == merc_QuestMark_QUEST_OFFERED);
    REQUIRE(page.line_count == 2);
    CHECK(page.line[0].sprite == 0);
    CHECK(page.line[1].sprite == 76); /* the item to get is shown */
    CHECK(std::string(page.line[0].text) == "Rats killed");
    CHECK(page.line[0].have == 0);
    CHECK(page.line[0].need == 2);
    CHECK(quest_text(got) == "Kill them.");
    e = find_message(got, merc_Envelope_quest_gifts_tag);
    REQUIRE(e);
    const merc_QuestGifts &gifts = e->body.quest_gifts;
    REQUIRE(gifts.gift_count == 5);
    CHECK(gifts.gift[0].kind == merc_QuestGift_Kind_EXPERIENCE);
    CHECK(gifts.gift[0].amount == 60);
    CHECK(gifts.gift[1].kind == merc_QuestGift_Kind_GOLD);
    CHECK(gifts.gift[1].amount == 250);
    CHECK(gifts.gift[2].kind == merc_QuestGift_Kind_ITEM);
    CHECK(gifts.gift[2].amount == 2);
    CHECK(gifts.gift[2].sprite == 77);
    CHECK(std::string(gifts.gift[2].name) == "Hat");
    CHECK_FALSE(gifts.gift[2].choice);
    CHECK(gifts.gift[3].choice);
    CHECK(std::string(gifts.gift[4].name) == "Bartering");

    CHECK_FALSE(find_message(r.me.answers(ask_auto_look(r.giver.nr())), merc_Envelope_quest_page_tag));

    r.quests({q, kill_rats(2)});
    got = r.me.answers(ask_look(r.giver.nr()));
    CHECK_FALSE(find_message(got, merc_Envelope_quest_page_tag));
    e = find_message(got, merc_Envelope_quest_list_tag);
    REQUIRE(e);
    REQUIRE(e->body.quest_list.row_count == 2);
    CHECK(e->body.quest_list.cn == (unsigned)r.giver.nr());
    CHECK(std::string(e->body.quest_list.npc) == "Jamil");
    CHECK(std::string(e->body.quest_list.row[0].title) == "Rats");
    CHECK(e->body.quest_list.row[0].rank == 2);
    CHECK(e->body.quest_list.row[1].quest == 2);
    CHECK(e->body.quest_list.row[1].mark == merc_QuestMark_QUEST_OFFERED);

    r.me.c.transfer_to(ARENA_X + 2 + TALK_RANGE, ARENA_Y);
    REQUIRE(r.me.c.distance_to(r.giver) == TALK_RANGE + 1);
    got = r.me.answers(ask_look(r.giver.nr()));
    CHECK(find_message(got, merc_Envelope_look_at_tag));
    CHECK_FALSE(find_message(got, merc_Envelope_quest_list_tag));
    r.accept(1);
    CHECK_FALSE(r.underway(1));
}

TEST_CASE("quests: a long text arrives whole, in pieces")
{
    QuestWorldRig r;
    Quest q = kill_rats();

    for (int n = 0; q.offer.size() < 1400; n++) {
        q.offer += std::to_string(n) + " ";
    }
    r.quests({q});
    const std::vector<merc_Envelope> got = r.me.answers(ask_look(r.giver.nr()));

    CHECK(quest_text(got) == q.offer);
    REQUIRE(got.back().which_body == merc_Envelope_quest_text_tag);
    CHECK_FALSE(got.back().body.quest_text.more);
    CHECK(find_message(got, merc_Envelope_quest_text_tag)->body.quest_text.more);
}

TEST_CASE("quests: many rewards arrive whole and in order, in as many messages as they need")
{
    constexpr int in_one = sizeof(merc_QuestGifts::gift) / sizeof(merc_QuestGift);

    for (const int count : {0, 1, in_one - 1, in_one, in_one + 1, 2 * in_one, 2 * in_one + 3}) {
        INFO("rewards: ", count);
        QuestWorldRig r;
        Quest q = kill_rats();
        std::vector<int> amounts;
        int messages = 0;

        q.rewards.clear();
        for (int n = 0; n < count; n++) {
            (n < count / 2 ? q.rewards : q.choice).push_back({QuestGift::gold, 0, 100 + n});
        }
        r.quests({q});
        for (const merc_Envelope &e : r.me.answers(ask_look(r.giver.nr()))) {
            if (e.which_body == merc_Envelope_quest_gifts_tag) {
                messages++;
                CHECK(e.body.quest_gifts.quest == 1);
                CHECK(e.body.quest_gifts.gift_count > 0);
                for (int n = 0; n < e.body.quest_gifts.gift_count; n++) {
                    CHECK(e.body.quest_gifts.gift[n].choice == ((int)amounts.size() >= count / 2));
                    amounts.push_back((int)e.body.quest_gifts.gift[n].amount);
                }
            }
        }
        REQUIRE((int)amounts.size() == count);
        for (int n = 0; n < count; n++) {
            CHECK(amounts[(size_t)n] == 100 + n);
        }
        CHECK(messages == (count + in_one - 1) / in_one);
    }
}

TEST_CASE("quests: of more than the list has room for the first are shown")
{
    constexpr int room = sizeof(merc_QuestList::row) / sizeof(merc_QuestListRow);
    QuestWorldRig r;
    std::vector<Quest> many;

    for (int n = 1; n <= room + 3; n++) {
        many.push_back(kill_rats(n));
    }
    r.quests(many);
    const std::vector<merc_Envelope> got = r.me.answers(ask_look(r.giver.nr()));
    const merc_Envelope *e = find_message(got, merc_Envelope_quest_list_tag);

    REQUIRE(e);
    REQUIRE(e->body.quest_list.row_count == room);
    CHECK(e->body.quest_list.row[0].quest == 1);
    CHECK(e->body.quest_list.row[room - 1].quest == (unsigned)room);
}

TEST_CASE("quests: what the NPC says is about how far the player is")
{
    QuestWorldRig r;
    Quest quiet = kill_rats(1, 1);

    r.quests({kill_rats(1, 1)});
    r.accept(1);
    CHECK(quest_text(r.me.answers(ask_look(r.giver.nr()))) == "Still there.");
    CHECK(quest_text(r.me.answers(ask_quest(merc_QuestAct_Action_READ, 1))) == "Kill them."); /* in the log */
    quiet.underway = "";
    r.quests({quiet});
    CHECK(quest_text(r.me.answers(ask_look(r.giver.nr()))) == "Kill them.");
    r.kill(RAT_KIND);
    CHECK(quest_text(r.me.answers(ask_look(r.giver.nr()))) == "Thanks.");
}

TEST_CASE("quests: after one is done the next of the chain is shown, else the window closes")
{
    QuestWorldRig r;
    Quest next = kill_rats(2);
    std::vector<merc_Envelope> got;

    next.after = {1};
    r.quests({kill_rats(1, 1), next});
    got = r.accept(1);
    const merc_Envelope *e = find_message(got, merc_Envelope_quest_list_tag);
    REQUIRE(e); /* nothing more to say: closed */
    CHECK(e->body.quest_list.row_count == 0);
    CHECK(e->body.quest_list.cn == (unsigned)r.giver.nr());
    r.kill(RAT_KIND);
    got = r.complete(1);
    e = find_message(got, merc_Envelope_quest_page_tag);
    REQUIRE(e);
    CHECK(e->body.quest_page.quest == 2);
}

TEST_CASE("quests: a merchant with one for the player asks first; the shop opens when he wants it, and stays open")
{
    QuestWorldRig r;
    const auto shop_opens = [](const std::vector<merc_Envelope> &got) {
        const merc_Envelope *e = find_message(got, merc_Envelope_look_at_tag);

        return e && e->body.look_at.extended;
    };
    const auto asks = [](const std::vector<merc_Envelope> &got) {
        const merc_Envelope *e = find_message(got, merc_Envelope_quest_list_tag);

        return e && e->body.quest_list.shop && e->body.quest_list.row_count == 1;
    };
    std::vector<merc_Envelope> got;

    r.giver->flags |= CF_MERCHANT;
    r.quests({kill_rats(1, 1)});
    got = r.me.answers(ask_look(r.giver.nr()));
    CHECK(asks(got));
    CHECK_FALSE(shop_opens(got));

    got = r.me.answers(ask_quest(merc_QuestAct_Action_SHOP, 0, r.giver.nr()));
    CHECK(shop_opens(got));
    CHECK_FALSE(asks(got));

    got = r.me.answers(ask_shop_again(r.giver.nr())); /* the client's own, while the shop is open */
    CHECK(shop_opens(got));
    CHECK_FALSE(asks(got));
    CHECK(asks(r.me.answers(ask_look(r.giver.nr())))); /* a click asks anew */

    r.accept(1);
    r.kill(RAT_KIND);
    r.complete(1);
    got = r.me.answers(ask_look(r.giver.nr())); /* nothing more for him: a shop as any other */
    CHECK(shop_opens(got));
    CHECK_FALSE(asks(got));
}

TEST_CASE("quests: an NPC on his rounds stands still for a minute while he talks about one, and only then")
{
    QuestWorldRig r;

    r.quests({kill_rats()});
    r.giver.walk_to(ARENA_X + 20, ARENA_Y);
    r.other.walk_to(ARENA_X + 20, ARENA_Y);
    r.me.answers(ask_look(r.giver.nr()));
    r.me.answers(ask_look(r.other.nr())); /* who has none walks on */
    CHECK_FALSE(r.giver.is_walking());
    CHECK(r.giver->npc.rest_time == globals()->ticker + minutes(1));
    CHECK(r.other->goto_x == ARENA_X + 20);
    CHECK(r.other->npc.rest_time == 0);
}

TEST_CASE("quests: who sells nothing opens no shop, whatever the client asks for")
{
    QuestWorldRig r;

    r.quests({kill_rats()});
    for (int cn : {r.giver.nr(), r.me.c.nr(), 0, MAXCHARS, -1}) {
        INFO("cn ", cn);
        CHECK_FALSE(find_message(r.me.answers(ask_quest(merc_QuestAct_Action_SHOP, 0, cn)), merc_Envelope_look_at_tag));
    }
}

TEST_CASE("quests: a kill counts by kind, by placed NPC, by monster class or by group, and only in the area asked for")
{
    QuestWorldRig r;
    Quest q = kill_rats(1, 9);

    game().areas.list = {{ARENA_X, ARENA_Y, ARENA_X + 5, ARENA_Y + 5, "The Cellar", 1}};
    q.objectives = {{.text = "kind", .count = 9, .kinds = {RAT_KIND}},
                    {.text = "placed", .count = 9, .npcs = {RAT_PLACED}},
                    {.text = "class", .count = 9, .monster_class = 3},
                    {.text = "group", .count = 9, .group = 27},
                    {.text = "there", .count = 9, .kinds = {RAT_KIND}, .area = "The Cellar"}};
    r.quests({q});
    r.kill(RAT_KIND); /* not on the quest yet */
    r.accept(1);
    const auto counts = [&r] {
        return r.state(1)->counts;
    };

    CHECK(counts() == std::vector<int>{0, 0, 0, 0, 0});
    r.kill(RAT_KIND);
    CHECK(counts() == std::vector<int>{1, 0, 0, 0, 1});
    r.kill(RAT_PLACED);
    CHECK(counts() == std::vector<int>{2, 1, 0, 0, 2});
    r.kill(RAT_KIND, -3); /* outside the cellar */
    CHECK(counts() == std::vector<int>{3, 1, 0, 0, 2});
    Character ghost = r.npc("Ghost", OTHER, 4, 1);
    ghost->monster_class = 3;
    ghost->any.group = 27;
    ghost.die(r.me.c);
    CHECK(counts() == std::vector<int>{3, 1, 1, 1, 2});
}

TEST_CASE("quests: a follower's kill counts for its master, nobody's for nobody, and in the arena none does")
{
    QuestWorldRig r;

    r.quests({kill_rats(1, 5)});
    r.accept(1);
    Character pet = r.npc("Ghost Companion", OTHER, 0, 2);
    pet->npc_state.master = r.me.c.nr();
    r.npc("Rat", RAT_KIND, 4, 1).die(pet);
    CHECK(r.state(1)->counts == std::vector<int>{1});
    r.npc("Rat", RAT_KIND, 4, 2).die(Character());
    r.npc("Rat", RAT_KIND, 4, 3).die(r.giver);
    CHECK(r.state(1)->counts == std::vector<int>{1});
    for (int y = ARENA_Y - 5; y < ARENA_Y + 5; y++) {
        for (int x = ARENA_X - 5; x < ARENA_X + 5; x++) {
            Tile::at(x, y)->flags |= MF_ARENA;
        }
    }
    r.kill(RAT_KIND);
    CHECK(r.state(1)->counts == std::vector<int>{1});
}

TEST_CASE("quests: more kills than asked for count no further, and the player hears of each that counts")
{
    QuestWorldRig r;

    r.quests({kill_rats(1, 1)});
    r.accept(1);
    all_told(r.me.ear);
    r.kill(RAT_KIND);
    std::string said = all_told(r.me.ear);
    CHECK(has(said, "Rats killed: 1/1"));
    CHECK(has(said, "ready to be handed in: Rats"));
    r.kill(RAT_KIND);
    said = all_told(r.me.ear);
    CHECK(said.find("Rats killed") == std::string::npos);
    CHECK(r.state(1)->counts == std::vector<int>{1});
}

TEST_CASE("quests: what is to be brought is looked for in the backpack, and only so many are taken")
{
    QuestWorldRig r;
    const int had = r.me.c->points_tot;

    r.quests({bring_cheese(1, 2)});
    r.accept(1);
    r.cheese(Carried::pack, 0);
    r.cheese(Carried::hand);
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    r.complete(1);
    CHECK(r.underway(1));
    r.cheese(Carried::pack, 4);
    r.cheese(Carried::pack, 9);
    CHECK(r.mark() == merc_QuestMark_QUEST_READY);
    r.complete(1);
    CHECK_FALSE(r.underway(1));
    CHECK(carried_of(r.me.c, CHEESE) == 1);
    CHECK_FALSE(r.me.c.hand().empty());
    CHECK(r.me.c->points_tot == had + 60);
}

TEST_CASE("quests: giving the NPC what it wants opens the quest, and the player keeps the thing")
{
    QuestWorldRig r;

    r.quests({bring_cheese()});
    Item it = r.cheese(Carried::hand);
    messages(r.me.ear);
    r.me.c.give_held_to(r.giver);
    CHECK(find_message(messages(r.me.ear), merc_Envelope_quest_page_tag));
    CHECK(carried_of(r.me.c, CHEESE) == 1);
    CHECK(it->carried == r.me.c.nr());
    CHECK(r.giver.hand().empty());
    CHECK_FALSE(r.underway(1));

    for (int slot = 0; slot < MAXINV; slot++) { /* no room: it stays in the hand */
        if (!r.me.c->item[slot]) {
            carry_item(r.me.c, Carried::pack, slot);
        }
    }
    it = r.cheese(Carried::hand);
    r.me.c->misc_action = DR_GIVE;
    r.me.c.give_held_to(r.giver);
    CHECK(r.me.c->misc_action == DR_IDLE); /* he does not go on giving */
    CHECK(r.me.c.hand().holds(it));
    CHECK(it->carried == r.me.c.nr());
}

TEST_CASE("quests: every reward is given, and of those to choose from the one chosen")
{
    QuestWorldRig r;
    Quest q = bring_cheese();

    q.rewards = {{QuestGift::exp, 0, 60}, {QuestGift::gold, 0, 250}, {QuestGift::item, HAT, 2}};
    q.choice = {{QuestGift::item, SCROLL, 1}, {QuestGift::item, HAT, 1}};
    r.quests({q});
    r.accept(1);
    r.cheese();
    const int had = r.me.c->points_tot, gold = r.me.c->gold;
    CHECK(has(text_of(r.complete(1, 2)), "Choose a reward")); /* there is no third */
    CHECK(r.underway(1));
    r.complete(1, 0);
    CHECK_FALSE(r.underway(1));
    CHECK(r.me.c->points_tot == had + 60);
    CHECK(r.me.c->gold == gold + 250);
    CHECK(carried_of(r.me.c, HAT) == 2);
    CHECK(carried_of(r.me.c, SCROLL) == 1);
    CHECK(carried_of(r.me.c, CHEESE) == 0);
    r.complete(1, 0); /* not twice */
    CHECK(r.me.c->points_tot == had + 60);
}

TEST_CASE("quests: the player is told what he took on, did, got and gave up, and sees his things change")
{
    QuestWorldRig r;
    Quest q = kill_rats(1, 1), points = kill_rats(2, 1), skill = kill_rats(3, 1);

    q.rewards = {{QuestGift::gold, 0, 250}, {QuestGift::item, HAT, 1}};
    points.rewards = {{QuestGift::points, 0, 1}};
    skill.rewards = {{QuestGift::skill, SK_STUN, SK_IMMUN}};
    r.quests({q, points, skill});
    CHECK(has(text_of(r.accept(1)), "Quest accepted: Rats"));
    r.kill(RAT_KIND);
    r.me.c->flags &= ~CF_UPDATE;
    const std::string text = text_of(r.complete(1));

    CHECK(has(text, "Quest completed: Rats"));
    CHECK(has(text, "You get 2G 50S."));
    CHECK(has(text, "You get a Hat."));
    CHECK(holds_well(r.me.c));
    CHECK(r.state(1)->counts.empty());

    r.accept(2);
    r.kill(RAT_KIND);
    CHECK(has(text_of(r.complete(2)), "You earned 1 point with the Cityguard."));

    r.me.c->skill[SK_STUN][ST_BARE] = 0;
    r.accept(3);
    CHECK(has(text_of(r.me.answers(ask_quest(merc_QuestAct_Action_ABANDON, 3, r.giver.nr()))), "Quest given up: Rats"));
    r.accept(3);
    r.kill(RAT_KIND);
    CHECK(has(text_of(r.complete(3)), "You learned Stun!"));
}

TEST_CASE("quests: each reward shows the new value at once, by itself")
{
    BlankWorld w;
    const Character c = make_player({.name = "Ann"});
    const struct {
        const char *what;
        QuestReward reward;
    } rows[] = {{"gold", {QuestGift::gold, 0, 250}}, {"a skill", {QuestGift::skill, SK_STUN, SK_IMMUN}}};

    c->skill[SK_STUN][ST_BARE] = 0;
    for (const auto &row : rows) {
        INFO("reward: ", row.what);
        c->flags &= ~CF_UPDATE;
        gift_rules(row.reward.gift).give(c, row.reward);
        CHECK(c.has(CF_UPDATE));
    }
}

TEST_CASE("quests: every reward is shown to the client as what it is")
{
    BlankWorld w;
    const Character c = make_player({.name = "Ann"});

    define_item_template(HAT, {.name = "Hat", .sprite = 77});
    c->skill[SK_STUN][ST_BARE] = 0;
    const auto shown = [c](const QuestReward &r) {
        merc_QuestGift out = merc_QuestGift_init_zero;

        gift_rules(r.gift).show(c, r, out);
        return out;
    };
    const merc_QuestGift exp = shown({QuestGift::exp, 0, 60}), gold = shown({QuestGift::gold, 0, 250}),
                         hats = shown({QuestGift::item, HAT, 2}), stun = shown({QuestGift::skill, SK_STUN, SK_IMMUN}),
                         points = shown({QuestGift::points, 0, 3}), lesson = shown({QuestGift::lesson, 0, 3});

    CHECK(exp.kind == merc_QuestGift_Kind_EXPERIENCE);
    CHECK(exp.amount == 60);
    CHECK(gold.kind == merc_QuestGift_Kind_GOLD);
    CHECK(gold.amount == 250);
    CHECK(hats.kind == merc_QuestGift_Kind_ITEM);
    CHECK(hats.amount == 2);
    CHECK(hats.sprite == 77);
    CHECK(std::string(hats.name) == "Hat");
    CHECK(stun.kind == merc_QuestGift_Kind_SKILL);
    CHECK(std::string(stun.name) == "Stun");
    CHECK(points.kind == merc_QuestGift_Kind_OTHER);
    CHECK(std::string(points.name) == "3 points with the Cityguard");
    CHECK(lesson.kind == merc_QuestGift_Kind_EXPERIENCE);
}

TEST_CASE("quests: without room for the reward nothing is taken; what is handed in makes room")
{
    QuestWorldRig r;
    Quest q = bring_cheese();

    q.rewards = {{QuestGift::item, HAT, 2}};
    r.quests({q});
    r.accept(1);
    r.cheese();
    for (int slot = 1; slot < MAXINV; slot++) {
        carry_item(r.me.c, Carried::pack, slot);
    }
    CHECK(has(text_of(r.complete(1)), "too full"));
    CHECK(r.underway(1));
    CHECK(carried_of(r.me.c, CHEESE) == 1);
    Item out(r.me.c->item[5]);
    r.me.c.release(out);
    out->used = USE_EMPTY;
    r.complete(1);
    CHECK_FALSE(r.underway(1));
    CHECK(carried_of(r.me.c, HAT) == 2);
    CHECK(free_slots(r.me.c) == 0);
}

TEST_CASE("quests: a skill is taught to those who lack it; templars learn the other one, a Seyan'Du both in turn")
{
    const struct {
        const char *who;
        unsigned kindred;
        std::vector<int> learns; /* one each time the quest is done */
    } rows[] = {{"a mercenary", KIN_MERCENARY, {SK_STUN}},
                {"a templar", KIN_TEMPLAR, {SK_IMMUN}},
                {"an arch templar", KIN_ARCHTEMPLAR, {SK_IMMUN}},
                {"a Seyan'Du", KIN_SEYAN_DU, {SK_STUN, SK_IMMUN}}};

    for (const auto &row : rows) {
        INFO("who: ", row.who);
        QuestWorldRig r;
        Quest q = bring_cheese();

        q.repeat = QuestRepeat::until_known;
        q.rewards = {{QuestGift::skill, SK_STUN, SK_IMMUN}};
        r.quests({q});
        r.me.c->kindred = row.kindred | KIN_MALE;
        r.me.c->skill[SK_STUN][ST_BARE] = r.me.c->skill[SK_IMMUN][ST_BARE] = 0;
        for (int skill : row.learns) {
            REQUIRE(r.mark() == merc_QuestMark_QUEST_OFFERED);
            r.accept(1);
            r.cheese();
            CHECK(r.me.c->skill[skill][ST_BARE] == 0);
            r.complete(1);
            CHECK(r.me.c->skill[skill][ST_BARE] == 1);
        }
        CHECK(r.mark() == merc_QuestMark_QUEST_NONE);
        CHECK(r.state(1)->times_done == (int)row.learns.size());
    }
}

TEST_CASE("quests: who knows the skill already can do the quest once, for the rest of the reward")
{
    QuestWorldRig r;
    Quest q = bring_cheese();

    q.repeat = QuestRepeat::until_known;
    q.rewards = {{QuestGift::skill, SK_STUN, SK_STUN}, {QuestGift::exp, 0, 60}};
    r.quests({q});
    r.me.c->kindred = KIN_MERCENARY | KIN_MALE;
    r.me.c->skill[SK_STUN][ST_BARE] = 7;
    CHECK(r.mark() == merc_QuestMark_QUEST_OFFERED);
    const std::vector<merc_Envelope> got = r.me.answers(ask_look(r.giver.nr()));
    const merc_Envelope *e = find_message(got, merc_Envelope_quest_gifts_tag);
    REQUIRE(e);
    REQUIRE(e->body.quest_gifts.gift_count == 1); /* no skill is promised */
    CHECK(e->body.quest_gifts.gift[0].kind == merc_QuestGift_Kind_EXPERIENCE);

    const int points = r.me.c->points_tot;
    r.accept(1);
    r.cheese();
    r.complete(1);
    CHECK(r.me.c->points_tot == points + 60);
    CHECK(r.me.c->skill[SK_STUN][ST_BARE] == 7);
    CHECK(r.mark() == merc_QuestMark_QUEST_NONE);
    r.accept(1);
    CHECK_FALSE(r.underway(1));
}

TEST_CASE("quests: a wall of a house between them: the player is told to come closer, unless there is nothing to say")
{
    QuestWorldRig r;
    const char *closer = "You must come closer to talk to Jamil.";
    const auto told = [&r] {
        return text_of(r.me.answers(ask_look(r.giver.nr())));
    };

    CHECK_FALSE(has(told(), closer));
    r.quests({kill_rats()});
    CHECK_FALSE(has(told(), closer));
    Tile(r.giver.pos())->flags |= MF_INDOORS;
    Tile(r.giver.pos())->light = 200;
    REQUIRE(r.me.c.sees(r.giver));
    CHECK(has(told(), closer));
    CHECK(r.mark() == merc_QuestMark_QUEST_OFFERED); /* seen from afar */
    r.accept(1);
    CHECK_FALSE(r.underway(1));
    Tile(r.me.c.pos())->flags |= MF_INDOORS;
    CHECK_FALSE(has(told(), closer));
    r.accept(1);
    CHECK(r.underway(1));
    r.quests({});
    Tile(r.me.c.pos())->flags &= ~MF_INDOORS;
    CHECK_FALSE(has(told(), closer));
}

TEST_CASE("quests: giving one up forgets what was counted, and it can be taken again")
{
    QuestWorldRig r;
    Quest again = kill_rats(2, 2);

    again.repeat = QuestRepeat::always;
    r.quests({kill_rats(1, 2), again});
    r.accept(1);
    r.kill(RAT_KIND);
    r.me.answers(ask_quest(merc_QuestAct_Action_ABANDON, 1));
    CHECK(r.state(1) == nullptr);
    CHECK(r.mark() == merc_QuestMark_QUEST_OFFERED);
    r.accept(1);
    CHECK(r.state(1)->counts == std::vector<int>{0});

    game().quests->log.entry(r.me.c, 2).times_done = 3; /* how often it was done stays */
    r.accept(2);
    r.me.answers(ask_quest(merc_QuestAct_Action_ABANDON, 2));
    REQUIRE(r.state(2));
    CHECK_FALSE(r.underway(2));
    CHECK(r.state(2)->times_done == 3);
}

TEST_CASE("quests: the log holds so many and no more")
{
    QuestWorldRig r;
    std::vector<Quest> all;

    for (int n = 1; n <= QUESTS_AT_ONCE + 1; n++) {
        all.push_back(kill_rats(n));
    }
    r.quests(all);
    for (int n = 1; n <= QUESTS_AT_ONCE; n++) {
        globals()->ticker += TICKS; /* (only so many questions a second) */
        r.accept(n);
        REQUIRE(r.underway(n));
    }
    CHECK(has(text_of(r.accept(QUESTS_AT_ONCE + 1)), "full"));
    CHECK_FALSE(r.underway(QUESTS_AT_ONCE + 1));
}

TEST_CASE("quests: a client that asks for what is not there gets nothing")
{
    QuestWorldRig r;

    r.quests({kill_rats()});
    const merc_Envelope wrong[] = {
            ask_quest(merc_QuestAct_Action_READ, 1),                /* not in his log */
            ask_quest(merc_QuestAct_Action_READ, 2, r.giver.nr()),  /* no such quest */
            ask_quest(merc_QuestAct_Action_READ, -1, r.giver.nr()), /* */
            ask_quest(merc_QuestAct_Action_READ, 1, r.other.nr()),  /* not hers */
            ask_quest(merc_QuestAct_Action_READ, 1, MAXCHARS + 5),  /* nobody */
            ask_quest(merc_QuestAct_Action_READ, 1, r.me.c.nr()),   /* himself */
            ask_quest(merc_QuestAct_Action_ACCEPT, 1),              /* from nobody */
            ask_quest(9, 1, r.giver.nr()),                          /* no such action */
            ask_quest(merc_QuestAct_Action_ABANDON, 1),             /* he has it not */
    };

    for (const merc_Envelope &e : wrong) {
        INFO("quest ", e.body.quest_act.quest, " at ", e.body.quest_act.cn);
        CHECK(r.me.answers(e).empty());
    }
    CHECK(has(text_of(r.complete(1)), "not done"));
    CHECK(r.state(1) == nullptr);
}

TEST_CASE("quests: the client is told of the log when it changes and only then")
{
    QuestWorldRig r;
    Quest q = kill_rats(1, 2);

    q.objectives.push_back({.goal = QuestGoal::bring, .text = "Cheese", .count = 1, .item = CHEESE});
    q.rank = 3;
    r.quests({q});
    const auto told = [&r] {
        messages(r.me.ear);
        sync_quests(r.me.ear.c);
        return messages(r.me.ear);
    };

    CHECK(told().empty());
    r.accept(1);
    std::vector<merc_Envelope> got = told();
    REQUIRE(got.size() == 1);
    merc_QuestLogEntry e = got[0].body.quest_log_entry;
    CHECK(e.quest == 1);
    CHECK(std::string(e.title) == "Rats");
    CHECK_FALSE(e.gone);
    CHECK_FALSE(e.ready);
    REQUIRE(e.line_count == 2);
    CHECK(e.line[0].need == 2);
    CHECK(e.rank == 3);
    CHECK(told().empty());

    r.kill(RAT_KIND); /* one of two is news as well */
    got = told();
    REQUIRE(got.size() == 1);
    CHECK(got[0].body.quest_log_entry.line[0].have == 1);
    CHECK(told().empty());
    r.kill(RAT_KIND);
    r.cheese();
    got = told();
    REQUIRE(got.size() == 1);
    e = got[0].body.quest_log_entry;
    CHECK(e.line[0].have == 2);
    CHECK(e.line[1].have == 1);
    CHECK(e.ready);

    r.complete(1);
    got = told();
    REQUIRE(got.size() == 1);
    CHECK(got[0].body.quest_log_entry.quest == 1);
    CHECK(got[0].body.quest_log_entry.gone);
    CHECK(told().empty());
}

TEST_CASE("quests: the window closes when the player walks away from the NPC")
{
    QuestWorldRig r;

    r.quests({kill_rats()});
    r.me.answers(ask_look(r.giver.nr()));
    sync_quests(r.me.ear.c);
    CHECK(messages(r.me.ear).empty());
    r.me.c.transfer_to(ARENA_X + 2 + TALK_RANGE, ARENA_Y);
    messages(r.me.ear);
    sync_quests(r.me.ear.c);
    std::vector<merc_Envelope> got = messages(r.me.ear);
    REQUIRE(got.size() == 1);
    CHECK(got[0].body.quest_list.cn == (unsigned)r.giver.nr());
    CHECK(got[0].body.quest_list.row_count == 0);
    sync_quests(r.me.ear.c);
    CHECK(messages(r.me.ear).empty()); /* told once */
}

TEST_CASE("quests: the window closes too when it asked about the shop, or a quest of a list is read in it")
{
    for (bool shop : {true, false}) {
        INFO("shop ", shop);
        QuestWorldRig r;

        r.quests({kill_rats()});
        if (shop) {
            r.giver->flags |= CF_MERCHANT;
            r.me.answers(ask_look(r.giver.nr()));
        } else {
            r.me.answers(ask_quest(merc_QuestAct_Action_READ, 1, r.giver.nr()));
        }
        CHECK(r.me.ear.c.quest_npc == r.giver.nr());
        r.me.c.transfer_to(ARENA_X + 2 + TALK_RANGE, ARENA_Y);
        messages(r.me.ear);
        sync_quests(r.me.ear.c);
        CHECK(find_message(messages(r.me.ear), merc_Envelope_quest_list_tag));
        CHECK(r.me.ear.c.quest_npc == 0);
    }
}

TEST_CASE("quests: once the shop is open instead, walking away closes no quest window")
{
    QuestWorldRig r;

    r.giver->flags |= CF_MERCHANT;
    r.quests({kill_rats()});
    r.me.answers(ask_look(r.giver.nr()));
    r.me.answers(ask_quest(merc_QuestAct_Action_SHOP, 0, r.giver.nr()));
    CHECK(r.me.ear.c.quest_npc == 0);
}

TEST_CASE("quests: one that got more to do while a player was on it goes on counting")
{
    QuestWorldRig r;
    const Item lever = make_item({.name = "lever", .flags = IF_USE, .x = ARENA_X, .y = ARENA_Y + 1});
    Quest q = kill_rats(1, 2);

    q.objectives.push_back({.goal = QuestGoal::use, .text = "Levers", .count = 1, .things = {lever.nr()}});
    r.quests({q});
    game().quests->log.entry(r.me.c, 1).underway = true; /* nothing counted yet: neither goal was there */
    r.kill(RAT_KIND);
    REQUIRE(r.state(1)->counts.size() == 2);
    CHECK(r.state(1)->counts[0] == 1);
    game().quests->log.entry(r.me.c, 1).counts.clear();
    CHECK(PlayerQuest(r.me.c, *game().quests->book.find(1)).count_use(lever));
    CHECK(r.state(1)->counts.size() == 2);
}

TEST_CASE("quest items: who has one leaves it for a player on the quest, as long as he lacks it")
{
    QuestWorldRig r;

    r.quests({collect_tails(1, 2)});
    CHECK(tails_of(r.kill(RAT_KIND), r.me.c).empty()); /* not on the quest */
    r.accept(1);
    CHECK(tails_of(r.kill(OTHER), r.me.c).empty()); /* he has none */

    Character body = r.kill(RAT_KIND);
    std::vector<Item> left = tails_of(body, r.me.c);
    REQUIRE(left.size() == 1);
    CHECK(left[0]->temp == TAIL);
    CHECK(left[0]->carried == (unsigned)body.nr());
    CHECK(has(all_told(r.me.ear), "left something for your quest"));

    stand_by(r.me.c, body);
    Shop(body).trade(r.me.c, slot_of(body, left[0]));
    CHECK(tails_of(r.me.c, r.me.c).size() == 1);
    CHECK(has(all_told(r.me.ear), "Tails: 1/2"));
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);

    body = r.kill(RAT_KIND);
    left = tails_of(body, r.me.c);
    REQUIRE(left.size() == 1);
    stand_by(r.me.c, body);
    Shop(body).trade(r.me.c, slot_of(body, left[0]));
    CHECK(r.mark() == merc_QuestMark_QUEST_READY);
    CHECK(tails_of(r.kill(RAT_KIND), r.me.c).empty()); /* he has all */
}

TEST_CASE("quest items: of what several graves hold for him he takes no more than he needs, one in his hand counts")
{
    QuestWorldRig r;
    const Character ann = r.me.c;

    r.quests({collect_tails(1, 2)});
    r.accept(1);
    const Character bodies[] = {r.kill(RAT_KIND), r.kill(RAT_KIND), r.kill(RAT_KIND)}; /* none searched yet */
    for (Character body : bodies) {
        REQUIRE(tails_of(body, ann).size() == 1);
    }
    const auto take_from = [&](Character body) {
        stand_by(ann, body);
        Shop(body).trade(ann, slot_of(body, tails_of(body, ann).at(0)));
    };

    take_from(bodies[0]);
    const Item first = tails_of(ann, ann).at(0);
    ann.release(first);
    ann.hand().hold(first);
    first->carried = ann.nr();
    take_from(bodies[1]);
    CHECK(tails_of(ann, ann).size() == 1);
    all_told(r.me.ear);
    take_from(bodies[2]);
    CHECK(has(all_told(r.me.ear), "You have all you need"));
    CHECK(tails_of(ann, ann).size() == 1);
    CHECK(tails_of(bodies[2], ann).size() == 1); /* it lies there still */
    CHECK(tails_of(r.kill(RAT_KIND), ann).empty());
}

TEST_CASE("quest items: a chance below a hundred leaves one now and then")
{
    QuestWorldRig r;
    Quest q = collect_tails(1, 1000);
    int found = 0;

    q.objectives[0].chance = 50;
    r.quests({q});
    r.accept(1);
    const Character rat = r.npc("Rat", RAT_KIND, 3, 5);
    for (int n = 0; n < 40; n++) {
        quest_loot(r.me.c, rat, rat);
        found += (int)tails_of(rat, r.me.c).size();
        rat.destroy_items(); /* the next one */
    }
    CHECK(found > 5);
    CHECK(found < 35);
}

TEST_CASE("quest items: each of the group who is on the quest finds his own, and sees no other's")
{
    QuestWorldRig r;
    ClientPlayer friend_{{.name = "Bob", .x = ARENA_X, .y = ARENA_Y + 2}, MAXPLAYER - 2};
    ClientPlayer third{{.name = "Cid", .x = ARENA_X + 1, .y = ARENA_Y + 2}, MAXPLAYER - 3};
    const Character ann = r.me.c, bob = friend_.c, cid = third.c;

    r.quests({collect_tails()});
    ann->player.group_members[1] = cid.nr(); /* in the group, not on the quest */
    cid->player.group_members[1] = ann.nr();
    join(ann, bob);
    REQUIRE(ann.group_in_sight().size() == 2);
    for (Character c : {ann, bob}) {
        game().quests->log.entry(c, 1) = {.quest = 1, .underway = true, .counts = {0}};
    }
    const Character body = r.kill(RAT_KIND);
    const std::vector<Item> anns = tails_of(body, ann), bobs = tails_of(body, bob);
    REQUIRE(anns.size() == 1);
    REQUIRE(bobs.size() == 1);
    CHECK(tails_of(body, cid).empty());
    for (Character c : {ann, bob, cid}) {
        stand_by(c, body);
    }
    const Shop grave(body);
    CHECK(grave.item_at(ann, slot_of(body, anns[0])).nr() == anns[0].nr());
    CHECK_FALSE(grave.item_at(ann, slot_of(body, bobs[0])));
    CHECK(grave.item_at(bob, slot_of(body, bobs[0])).nr() == bobs[0].nr());
    CHECK_FALSE(grave.item_at(bob, slot_of(body, anns[0])));
    CHECK_FALSE(grave.item_at(cid, slot_of(body, anns[0])));

    /* the window shows as much */
    messages(friend_.ear);
    bob.look_at(body, 0, 0, 1);
    int shown = 0;
    for (const merc_Envelope &e : messages(friend_.ear)) {
        for (unsigned n = 0; e.which_body == merc_Envelope_look_slots_tag && n < e.body.look_slots.slot_count; n++) {
            shown += e.body.look_slots.slot[n].sprite == 79;
        }
    }
    CHECK(shown == 1);

    /* out of sight he has no part in it */
    bob->x = 40, bob->y = 40;
    CHECK(tails_of(r.kill(RAT_KIND), bob).empty());
}

TEST_CASE("quest items: whose grave it is does not find the ordinary item in it while he is on the quest")
{
    QuestWorldRig r;
    Quest q = collect_tails();
    int row = 0;
    /* one with two ordinary hats, in the pack and worn, and a cheese; what of it lies in his grave */
    struct Left {
        int hats = 0, cheese = 0;
        size_t tails = 0;
        bool operator==(const Left &) const = default;
    };
    const auto killed_by = [&](Character killer, int temp = RAT_KIND) {
        const Character victim = r.npc("Rat", temp, 4, ++row);
        Left left;

        carry_item(victim, Carried::pack, 0, {.name = "Hat"})->temp = HAT;
        carry_item(victim, Carried::pack, 1, {.name = "Cheese"})->temp = CHEESE;
        carry_item(victim, Carried::worn, WN_HEAD, {.name = "Hat"})->temp = HAT;
        victim.die(killer);
        for (auto [slot, it] : victim.inventory()) {
            left.hats += it->temp == HAT;
            left.cheese += it->temp == CHEESE;
        }
        for (auto [slot, it] : victim.worn()) {
            left.hats += it->temp == HAT;
        }
        left.tails = tails_of(victim, r.me.c).size();
        return left;
    };

    q.objectives[0].instead_of = HAT;
    r.quests({q});
    CHECK(killed_by(r.me.c) == Left{2, 1, 0}); /* not on the quest */
    r.accept(1);
    CHECK(killed_by(r.me.c) == Left{0, 1, 1});
    CHECK(killed_by(r.me.c, OTHER) == Left{2, 1, 0}); /* not one of those the quest is about */
    const Character pet = r.npc("Ghost Companion", OTHER, 1, 3);
    pet->npc_state.master = r.me.c.nr();
    CHECK(killed_by(pet) == Left{0, 1, 1});

    /* the grave of a friend's kill is the friend's, who is not on the quest */
    ClientPlayer friend_{{.name = "Bob", .x = ARENA_X, .y = ARENA_Y + 2}, MAXPLAYER - 2};
    join(r.me.c, friend_.c);
    REQUIRE(friend_.c.group_in_sight().size() == 1);
    CHECK(killed_by(friend_.c) == Left{2, 1, 1});

    /* he has what he needs, and is still on the quest */
    const Item tail = carry_item(r.me.c, Carried::pack, 5, {.name = "Tail", .driver = IDR_QUESTITEM});
    tail->temp = TAIL;
    QuestItemData(tail).set_owner(r.me.c.nr());
    REQUIRE(r.mark() == merc_QuestMark_QUEST_READY);
    CHECK(killed_by(r.me.c) == Left{0, 1, 0});
    r.complete(1);
    REQUIRE_FALSE(r.underway(1));
    CHECK(killed_by(r.me.c) == Left{2, 1, 0});
}

TEST_CASE("quest items: a member of the group fetches his own from the killer's grave, and nothing else")
{
    QuestWorldRig r;
    ClientPlayer friend_{{.name = "Bob", .x = ARENA_X, .y = ARENA_Y + 2}, MAXPLAYER - 2};
    const Character ann = r.me.c, bob = friend_.c;

    r.quests({collect_tails()});
    join(ann, bob);
    game().quests->log.entry(bob, 1) = {.quest = 1, .underway = true, .counts = {0}};
    const Character rat = r.npc("Rat", RAT_KIND, 3, 5);
    const Item gem = carry_item(rat, Carried::pack, 0, {.name = "Gem"});
    const Item hat = carry_item(rat, Carried::worn, WN_HEAD, {.name = "Hat"});
    rat->gold = 500;
    rat.die(ann);
    REQUIRE((int)rat->corpse.owner == ann.nr());
    const std::vector<Item> his = tails_of(rat, bob);
    REQUIRE(his.size() == 1);

    const Item stone = make_item({.name = "Tombstone", .driver = IDR_TOMB, .x = rat->x + 1, .y = rat->y});
    TombData(stone).set_body((unsigned)rat.nr());
    const Shop grave(rat);
    for (Character c : {ann, bob}) {
        stand_by(c, rat);
    }
    CHECK_FALSE(grave.may_search(bob));
    CHECK(grave.has_quest_item_for(bob));
    CHECK_FALSE(grave.has_quest_item_for(ann)); /* it is not hers */
    all_told(friend_.ear);
    CHECK(item_kind(IDR_TOMB).use(bob, stone) == 1);
    CHECK_FALSE(grave.item_at(bob, slot_of(rat, gem)));
    CHECK_FALSE(grave.item_at(bob, MAXINV + WN_HEAD));
    grave.trade(bob, MAXINV + MAXWORN + 1); /* the gold */
    CHECK(bob->gold == 0);
    CHECK(rat->gold == 500);
    grave.trade(bob, slot_of(rat, his[0]));
    CHECK(tails_of(bob, bob).size() == 1);
    CHECK(item_kind(IDR_TOMB).use(bob, stone) == 0); /* there is nothing of his any more */
    CHECK(has(all_told(friend_.ear), "not yours"));

    CHECK(grave.item_at(ann, slot_of(rat, gem)).nr() == gem.nr());
    CHECK(grave.item_at(ann, MAXINV + WN_HEAD).nr() == hat.nr());
    ann->player.allowed_looter = bob.nr();
    CHECK(grave.may_search(bob));
    CHECK(grave.item_at(bob, slot_of(rat, gem)).nr() == gem.nr());
}

TEST_CASE("quest items: when the body has no room he gets it at once, and with a full backpack the next one")
{
    QuestWorldRig r;

    r.quests({collect_tails()});
    r.accept(1);
    const Character rat = r.npc("Rat", RAT_KIND, 3, 5);
    for (int slot = 0; slot < MAXINV; slot++) {
        carry_item(rat, Carried::pack, slot);
        carry_item(r.me.c, Carried::pack, slot);
    }
    all_told(r.me.ear);
    quest_loot(r.me.c, rat, rat);
    CHECK(has(all_told(r.me.ear), "your backpack is full"));
    CHECK(tails_of(r.me.c, r.me.c).empty());
    for (Item it : Item::all()) {
        CHECK(it->temp != TAIL); /* nor does it lie about anywhere */
    }
    const Item out(r.me.c->item[7]);
    r.me.c.release(out);
    out->used = USE_EMPTY;
    quest_loot(r.me.c, rat, rat);
    CHECK(tails_of(r.me.c, r.me.c).size() == 1);
    const std::string got = all_told(r.me.ear);
    CHECK(has(got, "You got a Tail."));
    CHECK(has(got, "Tails: 1/1"));
}

TEST_CASE("quest items: a chest has one for each who is on the quest, open or not, and what it holds besides")
{
    QuestWorldRig r;
    const Item chest = make_item({.name = "Chest",
                                  .flags = IF_USE | IF_USESPECIAL | IF_USEACTIVATE,
                                  .driver = IDR_CREATEITEM,
                                  .x = ARENA_X + 1,
                                  .y = ARENA_Y + 1});
    CreateData(chest).set_template_nr(HAT);
    chest->duration = 1000;
    Quest q = collect_tails();
    q.objectives[0].kinds.clear();
    q.objectives[0].things = {chest.nr()};
    r.quests({q});

    chest.use(r.me.c, false);
    CHECK(tails_of(r.me.c, r.me.c).empty()); /* not on the quest: only what is in it for all */
    CHECK(r.me.c.inventory().begin() != r.me.c.inventory().end());
    REQUIRE(chest->active);
    r.accept(1);
    chest.use(r.me.c, false); /* it is open and empty, but not for him */
    CHECK(tails_of(r.me.c, r.me.c).size() == 1);
    CHECK(r.me.c->cerrno == ERR_SUCCESS);
    chest.use(r.me.c, false);
    CHECK(tails_of(r.me.c, r.me.c).size() == 1);
    CHECK(r.me.c->cerrno == ERR_FAILED);
}

TEST_CASE("quest items: they can't be given away, sold, stored or dropped; the NPC who wants it opens the quest")
{
    QuestWorldRig r;
    const Character ann = r.me.c;
    const Character bob = make_player({.name = "Bob", .x = ARENA_X, .y = ARENA_Y + 2});
    const auto in_hand = [&] {
        const Item it = tails_of(ann, ann).at(0);

        ann.release(it);
        ann.hand().hold(it);
        it->carried = ann.nr();
        return it;
    };

    r.quests({collect_tails()});
    r.accept(1);
    const Character body = r.kill(RAT_KIND);
    stand_by(ann, body);
    Shop(body).trade(ann, slot_of(body, tails_of(body, ann).at(0)));

    const Item it = in_hand();
    CHECK_FALSE(it.may_give()); /* what dropping and the depot ask */
    ann.give_held_to(bob);
    CHECK(ann.hand().holds(it));
    CHECK(tails_of(bob, ann).empty());

    const Character merchant = r.npc("Merchant", 1502, 0, 3);
    merchant->flags |= CF_MERCHANT;
    merchant->gold = 100000;
    it->flags |= IF_MISC;
    ItemTemplate(HAT)->flags |= IF_MISC;
    merchant->npc.sale[0] = HAT;
    Shop(merchant).trade(ann, 0);
    CHECK(ann.hand().holds(it));

    messages(r.me.ear);
    ann.give_held_to(r.giver);
    CHECK(find_message(messages(r.me.ear), merc_Envelope_quest_page_tag));
    CHECK(ann.hand().empty());
    CHECK(tails_of(ann, ann).size() == 1); /* he hands it in with the quest */
    CHECK(tails_of(r.giver, ann).empty());
}

TEST_CASE("quest items: they stay with a player who dies")
{
    QuestWorldRig r;
    const Character ann = r.me.c;

    r.quests({collect_tails(1, 2)});
    r.accept(1);
    const auto own = [&](Carried where) {
        const Item it = carry_item(ann, where, 0, {.name = "Tail", .driver = IDR_QUESTITEM});

        it->temp = TAIL;
        QuestItemData(it).set_owner(ann.nr());
        return it;
    };
    const Item packed = own(Carried::pack), held = own(Carried::hand);
    ann.die(r.other);
    CHECK(ann->item[0] == (unsigned)packed.nr());
    CHECK(ann.hand().holds(held));
    CHECK(packed->used == USE_ACTIVE);
    CHECK(held->used == USE_ACTIVE);
    for (Character c : Character::all()) {
        if (c.is_body()) {
            CHECK(tails_of(c, ann).empty());
            CHECK(c.hand().empty());
        }
    }
}

TEST_CASE("quest items: they go with the quest, handed in or given up, wherever they are; another's do not count")
{
    QuestWorldRig r;
    const Character ann = r.me.c;
    const Character bob = make_player({.name = "Bob", .x = ARENA_X, .y = ARENA_Y + 2});
    const auto tail = [&](Character holder, Character owner, int slot) {
        const Item it = carry_item(holder, Carried::pack, slot, {.name = "Tail", .driver = IDR_QUESTITEM});

        it->temp = TAIL;
        QuestItemData(it).set_owner(owner.nr());
        return it;
    };

    r.quests({collect_tails()});
    game().quests->log.entry(bob, 1) = {.quest = 1, .underway = true, .counts = {0}};
    r.accept(1);
    const Item bobs = tail(ann, bob, 0);
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    const Item mine = tail(ann, ann, 1), spare = tail(ann, ann, 2), left = tail(r.other, ann, 0);
    CHECK(r.mark() == merc_QuestMark_QUEST_READY);
    r.complete(1);
    CHECK(r.state(1)->times_done == 1);
    for (Item it : {mine, spare, left}) {
        CHECK(it->used == USE_EMPTY);
    }
    CHECK(ann->item[1] == 0);
    CHECK(ann->item[2] == 0);
    CHECK(r.other->item[0] == 0);
    CHECK(bobs->used == USE_ACTIVE);

    r.quests({collect_tails()});
    game().quests->log.forget(ann, 1);
    r.accept(1);
    const Item again = tail(ann, ann, 1);
    r.me.answers(ask_quest(merc_QuestAct_Action_ABANDON, 1, 0));
    CHECK(again->used == USE_EMPTY);
    CHECK(ann->item[1] == 0);
}

TEST_CASE("quests: a kill counts for everyone of the group who is on the quest and in sight")
{
    QuestWorldRig r;
    const Character bob = make_player({.name = "Bob", .x = ARENA_X, .y = ARENA_Y + 2});
    const auto count_of = [](Character c) {
        return game().quests->log.find(c, 1)->counts.at(0);
    };

    r.quests({kill_rats(1, 5)});
    for (Character c : {r.me.c, bob}) {
        game().quests->log.entry(c, 1) = {.quest = 1, .underway = true, .counts = {0}};
    }
    r.kill(RAT_KIND);
    CHECK(count_of(r.me.c) == 1);
    CHECK(count_of(bob) == 0); /* no group */
    r.me.c->player.group_members[0] = bob.nr();
    r.kill(RAT_KIND);
    CHECK(count_of(bob) == 0); /* only one of them says so */
    join(r.me.c, bob);
    r.kill(RAT_KIND);
    CHECK(count_of(r.me.c) == 3);
    CHECK(count_of(bob) == 1);
    bob->x = 40, bob->y = 40;
    r.kill(RAT_KIND);
    CHECK(count_of(r.me.c) == 4);
    CHECK(count_of(bob) == 1); /* out of sight */
}

TEST_CASE("quest items: the last free place of a body is enough, the first one too")
{
    for (int free : {0, MAXINV - 1}) {
        QuestWorldRig r;

        r.quests({collect_tails()});
        r.accept(1);
        const Character rat = r.npc("Rat", RAT_KIND, 3, 5);
        for (int slot = 0; slot < MAXINV; slot++) {
            if (slot != free) {
                carry_item(rat, Carried::pack, slot);
            }
        }
        quest_loot(r.me.c, rat, rat);
        INFO(free);
        REQUIRE(tails_of(rat, r.me.c).size() == 1);
        CHECK(slot_of(rat, tails_of(rat, r.me.c)[0]) == free);
    }
}

TEST_CASE("quest items: one on the ground goes with the quest too, and leaves what lies on other tiles")
{
    QuestWorldRig r;
    const Item other = make_item({.name = "Stone", .x = ARENA_X + 4, .y = ARENA_Y});
    const Item it = make_item({.name = "Tail", .driver = IDR_QUESTITEM, .x = ARENA_X + 5, .y = ARENA_Y});

    it->temp = TAIL;
    QuestItemData(it).set_owner(r.me.c.nr());
    r.quests({collect_tails()});
    sweep_quest_items(); /* he is not on the quest */
    CHECK(it->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X + 5, ARENA_Y)->it == 0);
    CHECK(Tile::at(ARENA_X + 4, ARENA_Y)->it == (unsigned)other.nr());
}

TEST_CASE("a merchant's goods are for everybody, whatever his record says where a body has its owner")
{
    QuestWorldRig r;
    const Character merchant = r.npc("Merchant", 1502, 0, 3);

    merchant->flags |= CF_MERCHANT;
    merchant->corpse.owner = (unsigned short)r.other.nr();
    const Item hat = carry_item(merchant, Carried::pack, 0, {.name = "Hat"});
    CHECK(Shop(merchant).item_at(r.me.c, 0).nr() == hat.nr());
}

TEST_CASE("quests: what is to be delivered is given on accepting and taken by the NPC it ends with")
{
    QuestWorldRig r;
    const Character ann = r.me.c;
    Quest q = kill_rats();

    q.ender = OTHER;
    q.objectives = {{.goal = QuestGoal::deliver, .text = "Parcels", .count = 2, .item = TAIL}};
    r.quests({q});
    r.accept(1);
    CHECK(tails_of(ann, ann).size() == 2);
    CHECK(r.mark() == merc_QuestMark_QUEST_NONE);
    CHECK(quest_mark(ann, r.other) == merc_QuestMark_QUEST_READY);
    r.me.answers(ask_quest(merc_QuestAct_Action_COMPLETE, 1, r.other.nr()));
    CHECK(r.state(1)->times_done == 1);
    CHECK(tails_of(ann, ann).empty());
}

TEST_CASE("quests: a parcel that is lost leaves the quest open; given up and taken again there is a new one")
{
    QuestWorldRig r;
    const Character ann = r.me.c;
    Quest q = kill_rats();

    q.ender = OTHER;
    q.objectives = {{.goal = QuestGoal::deliver, .text = "Parcel", .count = 1, .item = TAIL}};
    r.quests({q});
    r.accept(1);
    const Item parcel = tails_of(ann, ann).at(0);
    ann.release(parcel); /* the trash can */
    parcel->used = USE_EMPTY;
    CHECK(quest_mark(ann, r.other) == merc_QuestMark_QUEST_UNDERWAY);
    CHECK(tails_of(r.kill(RAT_KIND), ann).empty()); /* nobody else has it */
    r.me.answers(ask_quest(merc_QuestAct_Action_ABANDON, 1, 0));
    r.accept(1);
    CHECK(quest_mark(ann, r.other) == merc_QuestMark_QUEST_READY);
}

TEST_CASE("quests: a delivery is not taken on without room for the parcel")
{
    QuestWorldRig r;
    Quest q = kill_rats();

    q.ender = OTHER;
    q.objectives = {{.goal = QuestGoal::deliver, .text = "Parcels", .count = 2, .item = TAIL}};
    r.quests({q});
    for (int slot = 0; slot < MAXINV - 1; slot++) {
        carry_item(r.me.c, Carried::pack, slot);
    }
    CHECK(has(text_of(r.accept(1)), "too full"));
    CHECK_FALSE(r.underway(1));
    CHECK(tails_of(r.me.c, r.me.c).empty());
    const Item out(r.me.c->item[3]);
    r.me.c.release(out);
    out->used = USE_EMPTY;
    r.accept(1);
    CHECK(r.underway(1));
    CHECK(tails_of(r.me.c, r.me.c).size() == 2);
}

TEST_CASE("quests: a talk counts when the player looks at the NPC from near, once he is on the quest")
{
    QuestWorldRig r;
    const Character ann = r.me.c;
    Quest q = kill_rats();

    q.objectives = {{.goal = QuestGoal::talk, .text = "Speak with Inga", .npcs = {OTHER}}};
    r.quests({q});
    r.me.answers(ask_look(r.other.nr()));
    r.accept(1);
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    r.me.answers(ask_look(r.giver.nr())); /* the wrong one */
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    const short x = r.other->x;
    r.other->x = (short)(ann->x + TALK_RANGE + 1);
    r.me.answers(ask_look(r.other.nr()));
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    r.other->x = x;
    CHECK(has(text_of(r.me.answers(ask_look(r.other.nr()))), "Speak with Inga: 1/1"));
    CHECK(r.mark() == merc_QuestMark_QUEST_READY);

    /* one that ends with whom he is sent to can be handed in at that same look */
    q.number = 2;
    q.ender = OTHER;
    r.quests({q});
    r.accept(2);
    const std::vector<merc_Envelope> got = r.me.answers(ask_look(r.other.nr()));
    const merc_Envelope *e = find_message(got, merc_Envelope_quest_page_tag);
    REQUIRE(e);
    CHECK(e->body.quest_page.mark == merc_QuestMark_QUEST_READY);
}

TEST_CASE("quests: an area is found by being in it, once the player is on the quest")
{
    QuestWorldRig r;
    Quest q = kill_rats();

    game().areas.list = {{ARENA_X + 5, ARENA_Y, ARENA_X + 9, ARENA_Y + 4, "The Cellar", 0}};
    q.objectives = {{.goal = QuestGoal::explore, .text = "The Cellar found", .area = "The Cellar"}};
    r.quests({q});
    const auto stand = [&](int x) {
        r.me.c->x = (short)x;
        messages(r.me.ear);
        sync_quests(r.me.ear.c);
        return text_of(messages(r.me.ear));
    };

    stand(ARENA_X + 6);
    CHECK_FALSE(r.state(1)); /* not on it */
    stand(ARENA_X);
    r.accept(1);
    CHECK(stand(ARENA_X + 4) == "");
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    CHECK(has(stand(ARENA_X + 5), "The Cellar found: 1/1"));
    CHECK(stand(ARENA_X + 6) == ""); /* told once */
    stand(ARENA_X);
    CHECK(r.mark() == merc_QuestMark_QUEST_READY); /* it stays found */
}

TEST_CASE("quests: things to use count once each, whatever else using them does")
{
    QuestWorldRig r;
    const auto candle = [](int dx, unsigned long long flags) {
        return make_item({.name = "Candle", .flags = flags, .x = ARENA_X + dx, .y = ARENA_Y + 2});
    };
    const Item one = candle(1, IF_USE), two = candle(2, IF_USE | IF_USEACTIVATE | IF_USEDEACTIVATE),
               three = candle(3, IF_USE);
    Quest q = kill_rats();

    two->duration = 1000;
    q.objectives = {{.goal = QuestGoal::use, .text = "Candles lit", .count = 2, .things = {one.nr(), two.nr()}}};
    r.quests({q});
    one.use(r.me.c, false);
    r.accept(1);
    const auto have = [&] {
        return PlayerQuest(r.me.c, *game().quests->book.find(1)).have(0);
    };
    CHECK(have() == 0); /* what he did before is nothing */
    two.use(r.me.c, false);
    CHECK(have() == 1);
    CHECK(two->active != 0);
    two.use(r.me.c, false);
    three.use(r.me.c, false);
    CHECK(have() == 1);
    CHECK(two->active == 0);
    all_told(r.me.ear);
    one.use(r.me.c, false);
    CHECK(r.me.c->cerrno == ERR_SUCCESS);
    CHECK(has(all_told(r.me.ear), "Candles lit: 2/2"));
    CHECK(r.mark() == merc_QuestMark_QUEST_READY);
    one.use(r.me.c, false);
    CHECK(r.me.c->cerrno == ERR_FAILED);
}

TEST_CASE("quests: a thing to be used with something in the hand says so, and leaves it there")
{
    QuestWorldRig r;
    const Character ann = r.me.c;
    const Item altar = make_item({.name = "Altar", .flags = IF_USE, .x = ARENA_X + 1, .y = ARENA_Y + 2});
    Quest q = kill_rats();

    q.objectives = {{.goal = QuestGoal::use, .text = "Offering", .item = CHEESE, .things = {altar.nr()}}};
    r.quests({q});
    r.accept(1);
    all_told(r.me.ear);
    altar.use(ann, false);
    CHECK(has(all_told(r.me.ear), "in your hand"));
    CHECK(r.mark() == merc_QuestMark_QUEST_UNDERWAY);
    const Item held = r.cheese(Carried::hand);
    altar.use(ann, false);
    CHECK(r.mark() == merc_QuestMark_QUEST_READY);
    CHECK(ann.hand().holds(held));
}

/* a potion's worth: the giver wants points for cheese */
static Quest points_for_cheese()
{
    Quest q = kill_rats();

    q.repeat = QuestRepeat::trade;
    q.objectives = {{.goal = QuestGoal::points, .text = "Points", .count = 6}};
    q.rewards = {{QuestGift::item, CHEESE, 1}};
    return q;
}

TEST_CASE("trades: settled on the spot as often as the player can pay, with nothing in his quest log")
{
    QuestWorldRig r;
    const Character ann = r.me.c;

    r.quests({points_for_cheese()});
    ann->player.bskills_at = 13;
    CHECK(r.mark() == merc_QuestMark_QUEST_OFFERED_AGAIN);
    const std::vector<merc_Envelope> page = r.me.answers(ask_look(r.giver.nr()));
    const merc_Envelope *e = find_message(page, merc_Envelope_quest_page_tag);
    REQUIRE(e);
    CHECK(e->body.quest_page.mark == merc_QuestMark_QUEST_READY);
    CHECK(e->body.quest_page.line[0].have == 6);
    CHECK_FALSE(has(text_of(r.accept(1)), "Quest accepted"));
    CHECK_FALSE(r.underway(1));
    for (int left : {7, 1}) {
        r.me.answers(ask_quest(merc_QuestAct_Action_COMPLETE, 1, r.giver.nr()));
        CHECK(Conversation::stronghold_points(ann) == left);
    }
    r.me.answers(ask_quest(merc_QuestAct_Action_COMPLETE, 1, r.giver.nr())); /* one point is not enough */
    CHECK(Conversation::stronghold_points(ann) == 1);
    CHECK(MAXINV - free_slots(ann) == 2);
    CHECK(PlayerQuest(ann, *game().quests->book.find(1)).at(GIVER) == merc_QuestMark_QUEST_UNDERWAY);
    CHECK(r.mark() == merc_QuestMark_QUEST_OFFERED_AGAIN);
}

TEST_CASE("handed_in: what a player gave for quests and trades already done, by item")
{
    QuestWorldRig r;
    const Character ann = r.me.c;
    Quest trade = bring_cheese(1, 1), dear = bring_cheese(2, 3), hat = bring_cheese(3, 1);

    trade.repeat = QuestRepeat::trade;
    hat.objectives[0].item = HAT;
    r.quests({trade, dear, hat, kill_rats(4)});
    CHECK(handed_in(ann, CHEESE) == 0);
    for (int given : {1, 2}) {
        r.cheese();
        r.complete(1);
        CHECK(handed_in(ann, CHEESE) == given);
    }
    r.accept(2);
    for (int slot = 0; slot < 3; slot++) {
        r.cheese(Carried::pack, slot);
    }
    CHECK(handed_in(ann, CHEESE) == 2); /* still in his backpack */
    r.complete(2);
    CHECK(handed_in(ann, CHEESE) == 5);
    CHECK(handed_in(ann, HAT) == 0);
    CHECK(handed_in(r.other, CHEESE) == 0);
}

TEST_CASE("trades: points make no room in a full backpack, and nothing is spent")
{
    QuestWorldRig r;
    const Character ann = r.me.c;

    r.quests({points_for_cheese()});
    ann->player.bskills_at = 6;
    for (int slot = 0; slot < MAXINV; slot++) {
        carry_item(ann, Carried::pack, slot);
    }
    CHECK(has(text_of(r.me.answers(ask_quest(merc_QuestAct_Action_COMPLETE, 1, r.giver.nr()))), "too full"));
    CHECK(Conversation::stronghold_points(ann) == 6);
}

TEST_CASE("quests: points are earned by a reward, and a lesson is worth what the player's points are")
{
    QuestWorldRig r;
    const Character ann = r.me.c;
    Quest q = points_for_cheese();

    q.objectives[0].count = 1;
    q.rewards = {{QuestGift::points, 0, 25}, {QuestGift::lesson, 0, 10}};
    r.quests({q});
    ann->player.bskills_at = 1;
    ann->points = ann->points_tot = 45123 * 3;
    const std::vector<merc_Envelope> page = r.me.answers(ask_look(r.giver.nr()));
    const merc_Envelope *e = find_message(page, merc_Envelope_quest_gifts_tag);
    REQUIRE(e);
    CHECK(e->body.quest_gifts.gift[0].kind == merc_QuestGift_Kind_OTHER);
    CHECK(std::string(e->body.quest_gifts.gift[0].name) == "25 points with the Cityguard");
    CHECK(e->body.quest_gifts.gift[1].amount == 30);
    r.me.answers(ask_quest(merc_QuestAct_Action_COMPLETE, 1, r.giver.nr()));
    CHECK(Conversation::stronghold_points(ann) == 25);
    CHECK(ann->points_tot == 45123 * 3 + 30);
}
