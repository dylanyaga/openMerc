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
 * The kinds of objectives (quest_goals.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/npc/conversation.h"
#include "game/items/item_data.h"
#include "game/quests/quest_goals.h"
#include "game/world/area.h"

#include <algorithm>
#include <bit>

int carried_of(Character player, int item_template)
{
    int n = 0;

    for (auto [slot, it] : player.inventory()) {
        n += it->temp == item_template && !it.is_quest_item();
    }
    return n;
}

namespace {

int have_counted(Character, const QuestObjective &o, int counted)
{
    return std::min(counted, o.count);
}

/* a bit for each thing he used */
int have_used(Character, const QuestObjective &o, int counted)
{
    return std::min(std::popcount((unsigned)counted), o.count);
}

int have_points(Character player, const QuestObjective &o, int)
{
    return std::clamp(Conversation::stronghold_points(player), 0, o.count);
}

void spend_points(Character player, const QuestObjective &o)
{
    player->player.bs_points += o.count; /* those spent */
}

bool is_there(const QuestObjective &o, Character player)
{
    return game().areas.is_in(o.area, player->x, player->y);
}

int have_carried(Character player, const QuestObjective &o, int)
{
    return std::min(carried_of(player, o.item), o.count);
}

bool ordinary(Character, Item it)
{
    return !it.is_quest_item();
}

bool his_own(Character player, Item it)
{
    return it.is_quest_item() && QuestItemData(it).owner() == player.nr();
}

int have_own(Character player, const QuestObjective &o, int)
{
    int n = 0;

    for (auto [slot, it] : player.inventory()) {
        n += it->temp == o.item && his_own(player, it);
    }
    return std::min(n, o.count);
}

/* as many as are asked for, of those that count */
template <bool (*counts)(Character, Item)> void hand_in(Character player, const QuestObjective &o)
{
    int left = o.count;

    for (int slot = 0; slot < MAXINV && left; slot++) {
        Item it(player->item[slot]);

        if (it && it->temp == o.item && counts(player, it)) {
            player.release(it);
            it->used = USE_EMPTY;
            left--;
        }
    }
}

int item_wanted(const QuestObjective &o)
{
    return o.item;
}

bool one_of(const std::vector<int> &list, int n)
{
    return std::find(list.begin(), list.end(), n) != list.end();
}

constexpr GoalRules kill{.have = have_counted, .counts_death = who_fits};
constexpr GoalRules bring{.have = have_carried, .hand_in = hand_in<ordinary>, .item = item_wanted};

constexpr GoalRules collect{.have = have_own, .hand_in = hand_in<his_own>, .item = item_wanted, .personal = true};

constexpr GoalRules deliver{
        .have = have_own, .hand_in = hand_in<his_own>, .item = item_wanted, .personal = true, .given = true};
constexpr GoalRules talk{.have = have_counted, .counts_talk = who_fits};
constexpr GoalRules explore{.have = have_counted, .counts_place = is_there};
constexpr GoalRules use{.have = have_used, .item = item_wanted, .of_things = true};
constexpr GoalRules points{.have = have_points, .hand_in = spend_points};

} // namespace

/* any of the ways to name him will do; the place must fit too */
bool who_fits(const QuestObjective &o, Character victim)
{
    const int placed = victim->temp; /* a placed NPC is a template of its own, made from its kind */
    const int kind = CharTemplate(placed)->temp ? (int)CharTemplate(placed)->temp : placed;
    const bool wanted = one_of(o.kinds, kind) || one_of(o.npcs, placed) ||
                        (o.monster_class && victim->monster_class == o.monster_class) ||
                        (o.group && victim->any.group == o.group);

    return wanted && (o.area.empty() || game().areas.is_in(o.area, victim->x, victim->y));
}

const GoalRules &goal_rules(QuestGoal goal)
{
    static constexpr const GoalRules *rows[] = {&kill, &bring,   &collect, &deliver,
                                                &talk, &explore, &use,     &points}; /* in QuestGoal's order */

    return *rows[(int)goal];
}
