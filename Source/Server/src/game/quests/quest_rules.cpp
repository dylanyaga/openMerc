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
 * The rules of the quests (quest_rules.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/quests/quest_gifts.h"
#include "game/quests/quest_goals.h"
#include "game/quests/quest_items.h"
#include "game/quests/quest_rules.h"
#include "game/quests/quests.h"

#include <algorithm>
#include <functional>

namespace {

bool done_before(Character player, int quest)
{
    const QuestState *s = game().quests->log.find(player, quest);

    return s && s->times_done > 0;
}

/* there is a skill in it the player has not learned */
bool teaches(Character player, const Quest &q)
{
    const auto new_to_him = [player](const QuestReward &r) {
        return r.gift == QuestGift::skill && skill_taught(player, r);
    };

    return std::any_of(q.rewards.begin(), q.rewards.end(), new_to_him) ||
           std::any_of(q.choice.begin(), q.choice.end(), new_to_him);
}

int slots_for(const QuestReward &r)
{
    const GiftRules &rules = gift_rules(r.gift);

    return rules.slots ? rules.slots(r) : 0;
}

int free_slots(Character player)
{
    return (int)std::count(std::begin(player->item), std::end(player->item), 0u);
}

int quests_underway(Character player)
{
    const std::vector<QuestState> &all = game().quests->log.of(player);

    return (int)std::count_if(all.begin(), all.end(), [](const QuestState &s) { return s.underway; });
}

} // namespace

PlayerQuest::PlayerQuest(Character player, const Quest &quest)
    : player_(player), quest_(quest), state_(game().quests->log.find(player, quest.number))
{}

bool PlayerQuest::underway() const
{
    return state_ && state_->underway;
}

bool PlayerQuest::may_repeat() const
{
    switch (quest_.repeat) {
    case QuestRepeat::always:
    case QuestRepeat::trade:
        return true;
    case QuestRepeat::hours:
        return !state_ || !state_->times_done ||
               (int64_t)merc_time() - state_->last_done >= quest_.repeat_hours * (int64_t)3600;
    case QuestRepeat::until_known:
        if (teaches(player_, quest_)) {
            return true;
        }
        break; /* he knows it all: once, for the rest of the reward */
    case QuestRepeat::never:
        break;
    }
    return !state_ || !state_->times_done;
}

bool PlayerQuest::offered() const
{
    const auto done = [this](int q) {
        return done_before(player_, q);
    };
    const auto taken = [this](int q) {
        const QuestState *s = game().quests->log.find(player_, q);
        return s && (s->underway || s->times_done > 0);
    };

    return !underway() && player_.rank() >= quest_.least_rank && may_repeat() &&
           std::all_of(quest_.after.begin(), quest_.after.end(), done) &&
           std::none_of(quest_.not_with.begin(), quest_.not_with.end(), taken);
}

int PlayerQuest::have(size_t n) const
{
    const QuestObjective &o = quest_.objectives[n];

    return goal_rules(o.goal).have(player_, o, state_ && n < state_->counts.size() ? state_->counts[n] : 0);
}

bool PlayerQuest::ready() const
{
    for (size_t n = 0; n < quest_.objectives.size(); n++) {
        if (have(n) < quest_.objectives[n].count) {
            return false;
        }
    }
    return underway() || (is_trade() && offered());
}

bool PlayerQuest::is_trade() const
{
    return quest_.repeat == QuestRepeat::trade;
}

merc_QuestMark PlayerQuest::at(int npc) const
{
    if (is_trade()) {
        return npc != quest_.giver || !offered() ? merc_QuestMark_QUEST_NONE
               : ready()                         ? merc_QuestMark_QUEST_READY
                                                 : merc_QuestMark_QUEST_UNDERWAY;
    }
    if (npc == quest_.ender && underway()) {
        return ready() ? merc_QuestMark_QUEST_READY : merc_QuestMark_QUEST_UNDERWAY;
    }
    if (npc == quest_.giver && offered()) {
        const bool again = quest_.repeat == QuestRepeat::always || quest_.repeat == QuestRepeat::hours;
        return again ? merc_QuestMark_QUEST_OFFERED_AGAIN : merc_QuestMark_QUEST_OFFERED;
    }
    return merc_QuestMark_QUEST_NONE;
}

const char *PlayerQuest::accept() const
{
    if (!offered() || is_trade()) {
        return "This quest is not for you now.";
    }
    if (quests_underway(player_) >= QUESTS_AT_ONCE) {
        return "Your quest log is full. Give up a quest first.";
    }
    int parcels = 0;
    for (const QuestObjective &o : quest_.objectives) {
        parcels += goal_rules(o.goal).given ? o.count : 0;
    }
    if (parcels > free_slots(player_)) {
        return "Your backpack is too full for what you are to deliver.";
    }
    QuestState &s = game().quests->log.entry(player_, quest_.number);

    s.underway = true;
    s.counts.assign(quest_.objectives.size(), 0);
    player_.log(1, "Quest accepted: %s\n", quest_.title.c_str());
    chlog(player_.nr(), "Takes quest %d (%s)", quest_.number, quest_.title.c_str());
    give_parcels(player_, quest_);
    return nullptr;
}

const char *PlayerQuest::complete(unsigned choice) const
{
    if (!ready()) {
        return "You have not done all of it yet.";
    }
    if (!quest_.choice.empty() && choice >= quest_.choice.size()) {
        return "Choose a reward first.";
    }
    std::vector<QuestReward> gifts = quest_.rewards;
    if (!quest_.choice.empty()) {
        gifts.push_back(quest_.choice[choice]);
    }

    /* what is handed in makes room for what is given */
    int room = free_slots(player_);
    for (const QuestObjective &o : quest_.objectives) {
        room += goal_rules(o.goal).hand_in && goal_rules(o.goal).item ? o.count : 0;
    }
    for (const QuestReward &r : gifts) {
        room -= slots_for(r);
    }
    if (room < 0) {
        return "Your backpack is too full for the reward.";
    }

    for (const QuestObjective &o : quest_.objectives) {
        if (goal_rules(o.goal).hand_in) {
            goal_rules(o.goal).hand_in(player_, o);
        }
    }
    QuestState &s = game().quests->log.entry(player_, quest_.number);

    s.underway = false;
    s.counts.clear();
    s.times_done++;
    s.last_done = (int64_t)merc_time();
    sweep_quest_items(); /* those he had too many of */
    if (!is_trade()) {
        player_.log(1, "Quest completed: %s\n", quest_.title.c_str());
    }
    chlog(player_.nr(), "Completes quest %d (%s)", quest_.number, quest_.title.c_str());
    for (const QuestReward &r : gifts) {
        gift_rules(r.gift).give(player_, r);
    }
    player_.update();
    return nullptr;
}

const char *PlayerQuest::abandon() const
{
    if (!underway()) {
        return "You are not on this quest.";
    }
    if (state_->times_done) {
        QuestState &s = game().quests->log.entry(player_, quest_.number);

        s.underway = false;
        s.counts.clear();
    } else {
        game().quests->log.forget(player_, quest_.number);
    }
    sweep_quest_items();
    player_.log(1, "Quest given up: %s\n", quest_.title.c_str());
    chlog(player_.nr(), "Gives up quest %d (%s)", quest_.number, quest_.title.c_str());
    return nullptr;
}

/* one more of what the log counts */
void PlayerQuest::progress(size_t n) const
{
    const QuestObjective &o = quest_.objectives[n];
    QuestState &s = game().quests->log.entry(player_, quest_.number);

    s.counts.resize(quest_.objectives.size());
    if (s.counts[n] >= o.count) {
        return;
    }
    s.counts[n]++;
    tell_progress(n);
}

void PlayerQuest::tell_progress(size_t n) const
{
    player_.log(1, "%s: %d/%d\n", quest_.objectives[n].text.c_str(), have(n), quest_.objectives[n].count);
    if (ready()) {
        player_.log(1, "Quest ready to be handed in: %s\n", quest_.title.c_str());
    }
}

void PlayerQuest::count(bool (*GoalRules::*counts)(const QuestObjective &, Character), Character who) const
{
    if (!underway()) {
        return;
    }
    for (size_t n = 0; n < quest_.objectives.size(); n++) {
        const QuestObjective &o = quest_.objectives[n];
        const auto does = goal_rules(o.goal).*counts;

        if (does && have(n) < o.count && does(o, who)) {
            progress(n);
        }
    }
}

void PlayerQuest::count_death(Character victim) const
{
    count(&GoalRules::counts_death, victim);
}

void PlayerQuest::count_talk(Character npc) const
{
    count(&GoalRules::counts_talk, npc);
}

void PlayerQuest::count_place() const
{
    count(&GoalRules::counts_place, player_);
}

bool PlayerQuest::count_use(Item thing) const
{
    bool counted = false;

    for (size_t n = 0; underway() && n < quest_.objectives.size(); n++) {
        const QuestObjective &o = quest_.objectives[n];
        const auto at = std::find(o.things.begin(), o.things.end(), thing.nr());

        if (!goal_rules(o.goal).of_things || at == o.things.end() || have(n) >= o.count) {
            continue;
        }
        if (const Item held = player_.hand().item(); o.item && (!held || held->temp != o.item)) {
            player_.log(1, "You need a %s in your hand for that.\n", ItemTemplate(o.item)->reference);
            continue;
        }
        QuestState &s = game().quests->log.entry(player_, quest_.number);
        const int bit = 1 << (at - o.things.begin());

        s.counts.resize(quest_.objectives.size());
        if (!(s.counts[n] & bit)) {
            s.counts[n] |= bit;
            tell_progress(n);
            counted = true;
        }
    }
    return counted;
}

int handed_in(Character player, int item_template)
{
    int n = 0;

    for (const QuestState &s : game().quests->log.of(player)) {
        const Quest *q = game().quests->book.find(s.quest);

        for (const QuestObjective &o : q ? q->objectives : std::vector<QuestObjective>{}) {
            if (goal_rules(o.goal).hand_in && o.item == item_template) {
                n += s.times_done * o.count;
            }
        }
    }
    return n;
}

/* does it for each quest he has under way */
static void each_underway(Character player, const std::function<void(const PlayerQuest &)> &what)
{
    const std::vector<QuestState> list = game().quests->log.of(player); /* a copy: counting may change it */

    for (const QuestState &s : list) {
        if (const Quest *q = s.underway ? game().quests->book.find(s.quest) : nullptr) {
            what(PlayerQuest(player, *q));
        }
    }
}

merc_QuestMark quest_mark(Character player, Character npc)
{
    /* what is shown when an NPC has several, the first of these he finds */
    static constexpr merc_QuestMark order[] = {merc_QuestMark_QUEST_READY, merc_QuestMark_QUEST_OFFERED,
                                               merc_QuestMark_QUEST_OFFERED_AGAIN, merc_QuestMark_QUEST_UNDERWAY};
    unsigned found = 0;

    if (!player.is_player() || npc.is_player() || npc.is_body()) {
        return merc_QuestMark_QUEST_NONE;
    }
    for (int number : game().quests->book.of_npc(npc->temp)) {
        const Quest &q = *game().quests->book.find(number);
        merc_QuestMark mark = PlayerQuest(player, q).at(npc->temp);

        if (q.repeat == QuestRepeat::trade && mark != merc_QuestMark_QUEST_NONE) {
            mark = merc_QuestMark_QUEST_OFFERED_AGAIN; /* he has nothing the player began */
        }
        found |= 1u << mark;
    }
    for (merc_QuestMark mark : order) {
        if (found & 1u << mark) {
            return mark;
        }
    }
    return merc_QuestMark_QUEST_NONE;
}

bool quest_near(Character player, Character npc)
{
    return npc.active() && !npc.is_player() && !npc.is_body() && player.can_talk_to(npc);
}

std::vector<Character> quest_sharers(Character killer)
{
    const Character player = killer.is_player() ? killer : killer.master();

    if (!player.living() || !player.is_player()) {
        return {};
    }
    std::vector<Character> all = player.group_in_sight();

    all.insert(all.begin(), player);
    return all;
}

void quest_death(Character killer, Character victim)
{
    if (victim.is_player()) {
        return;
    }
    for (Character player : quest_sharers(killer)) {
        each_underway(player, [victim](const PlayerQuest &q) { q.count_death(victim); });
    }
}

void quest_talk(Character player, Character npc)
{
    each_underway(player, [npc](const PlayerQuest &q) { q.count_talk(npc); });
}

void quest_place(Character player)
{
    each_underway(player, [](const PlayerQuest &q) { q.count_place(); });
}

bool quest_use(Character player, Item thing)
{
    bool counted = false;

    if (player.is_player()) {
        each_underway(player, [&](const PlayerQuest &q) { counted |= q.count_use(thing); });
    }
    return counted;
}
