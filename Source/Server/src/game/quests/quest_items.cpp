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
 * Quest items (quest_items.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/items/item_data.h"
#include "game/quests/quest_goals.h"
#include "game/quests/quest_items.h"
#include "game/quests/quest_rules.h"
#include "game/quests/quests.h"

#include <algorithm>

namespace {

/* how many he still lacks of what an objective collects: those in his hand are not in the way of the count */
int still_lacking(Character player, const QuestObjective &o)
{
    const auto his = [&](Item it) {
        return it.is_quest_item() && it->temp == o.item && QuestItemData(it).owner() == player.nr();
    };
    int n = o.count - his(player.hand().item());

    for (auto [slot, it] : player.inventory()) {
        n -= his(it);
    }
    return n;
}

/* the quest items he still lacks where `here` says they are, one of each */
template <class Here> std::vector<int> lacking(Character player, Here here)
{
    std::vector<int> items;

    for (const QuestState &s : game().quests->log.of(player)) {
        const Quest *q = s.underway ? game().quests->book.find(s.quest) : nullptr;

        for (size_t n = 0; q && n < q->objectives.size(); n++) {
            const QuestObjective &o = q->objectives[n];

            if (goal_rules(o.goal).personal && here(o) && still_lacking(player, o) > 0 &&
                (o.chance >= 100 || RANDOM(100) < o.chance)) {
                items.push_back(o.item);
            }
        }
    }
    return items;
}

Item make_for(Character player, int item_template)
{
    const Item it = Item::create(item_template);

    if (it) {
        QuestItemData(it).set_owner(player.nr());
    }
    return it;
}

/* a body is not alive: take() is not for it */
bool lay_in(Character body, Item it)
{
    for (int slot = 0; slot < MAXINV; slot++) {
        if (!body->item[slot]) {
            body->item[slot] = (unsigned)it.nr();
            it->carried = body.nr();
            return true;
        }
    }
    return false;
}

bool give_to(Character player, Item it)
{
    if (!player.take(it)) {
        player.log(0, "There is a %s for you, but your backpack is full.\n", it->reference);
        it->used = USE_EMPTY;
        return false;
    }
    player.log(1, "You got a %s.\n", it->reference);
    chlog(player.nr(), "Got quest item %s (t=%d)", it->name, it->temp);
    quest_item_taken(player, it);
    return true;
}

} // namespace

void quest_loot(Character killer, Character victim, Character body)
{
    if (victim.is_player()) {
        return;
    }
    for (Character player : quest_sharers(killer)) {
        for (int item : lacking(player, [victim](const QuestObjective &o) { return who_fits(o, victim); })) {
            const Item it = make_for(player, item);

            if (!it) {
                continue;
            }
            if (lay_in(body, it)) {
                player.log(1, "%s left something for your quest: %s.\n", victim->name, it->reference);
            } else {
                give_to(player, it);
            }
        }
    }
}

void give_parcels(Character player, const Quest &quest)
{
    for (const QuestObjective &o : quest.objectives) {
        for (int n = 0; goal_rules(o.goal).given && n < o.count; n++) {
            if (const Item it = make_for(player, o.item)) {
                give_to(player, it);
            }
        }
    }
}

bool quest_search(Character player, Item container)
{
    const auto in_it = [container](const QuestObjective &o) {
        return std::find(o.things.begin(), o.things.end(), container.nr()) != o.things.end();
    };
    bool found = false;

    if (!player.is_player()) {
        return false;
    }
    for (int item : lacking(player, in_it)) {
        if (const Item it = make_for(player, item)) {
            found |= give_to(player, it);
        }
    }
    return found;
}

bool quest_item_spare(Character player, Item it)
{
    const Quest *q = it.is_quest_item() ? game().quests->book.collecting(it->temp) : nullptr;

    return q && std::any_of(q->objectives.begin(), q->objectives.end(), [&](const QuestObjective &o) {
               return goal_rules(o.goal).personal && o.item == it->temp && still_lacking(player, o) <= 0;
           });
}

void quest_item_taken(Character player, Item it)
{
    const Quest *q = it.is_quest_item() ? game().quests->book.collecting(it->temp) : nullptr;

    for (size_t n = 0; q && n < q->objectives.size(); n++) {
        if (goal_rules(q->objectives[n].goal).personal && q->objectives[n].item == it->temp) {
            PlayerQuest(player, *q).tell_progress(n);
        }
    }
}

void sweep_quest_items()
{
    for (Item it : Item::all()) {
        if (!it.is_quest_item()) {
            continue;
        }
        const Character owner(QuestItemData(it).owner());
        const Quest *q = game().quests->book.collecting(it->temp);

        if (q && owner.sane() && owner.is_player() && PlayerQuest(owner, *q).underway()) {
            continue;
        }
        if (const Character holder((int)it->carried); holder) {
            holder.release(it);
        } else if (it->x > 0 && Tile::at(it->x, it->y)->it == (unsigned)it.nr()) {
            Tile::at(it->x, it->y)->it = 0;
        }
        it->used = USE_EMPTY;
    }
}
