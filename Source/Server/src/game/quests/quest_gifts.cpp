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
 * The kinds of rewards (quest_gifts.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/quests/quest_gifts.h"
#include "Common/proto_text.h"
#include "game/npc/conversation.h"
#include "Common/skill_table.h"

namespace {

void give_exp(Character player, const QuestReward &r)
{
    player.give_exp(r.amount, 0, -1);
}

void show_exp(Character, const QuestReward &r, merc_QuestGift &out)
{
    out.kind = merc_QuestGift_Kind_EXPERIENCE;
    out.amount = (uint32_t)r.amount;
}

void give_gold(Character player, const QuestReward &r)
{
    player->gold += r.amount;
    player.log(1, "You get %dG %dS.\n", r.amount / 100, r.amount % 100);
    player.update();
}

void show_gold(Character, const QuestReward &r, merc_QuestGift &out)
{
    out.kind = merc_QuestGift_Kind_GOLD;
    out.amount = (uint32_t)r.amount;
}

void give_item(Character player, const QuestReward &r)
{
    for (int n = 0; n < r.amount; n++) {
        Item it = Item::create_or_log(r.what, "a quest's reward");

        if (it && player.receive(it)) {
            player.log(1, "You get a %s.\n", it->reference);
        }
    }
}

void show_item(Character, const QuestReward &r, merc_QuestGift &out)
{
    out.kind = merc_QuestGift_Kind_ITEM;
    out.amount = (uint32_t)r.amount;
    out.sprite = (uint32_t)ItemTemplate(r.what)->sprite[0];
    put_text(out.name, ItemTemplate(r.what)->name);
}

int item_slots(const QuestReward &r)
{
    return r.amount;
}

void give_skill(Character player, const QuestReward &r)
{
    const int skill = skill_taught(player, r);

    if (skill) {
        player->skill[skill][ST_BARE] = 1;
        player.log(0, "You learned %s!\n", skill_table[skill].name);
        player.update();
    }
}

void show_skill(Character player, const QuestReward &r, merc_QuestGift &out)
{
    const int skill = skill_taught(player, r);

    out.kind = merc_QuestGift_Kind_SKILL;
    put_text(out.name, skill_table[skill ? skill : r.what].name);
}

void give_points(Character player, const QuestReward &r)
{
    player->player.bs_points -= r.amount; /* those spent */
    player.log(1, "You earned %d point%s with the Cityguard.\n", r.amount, r.amount == 1 ? "" : "s");
}

void show_points(Character, const QuestReward &r, merc_QuestGift &out)
{
    out.kind = merc_QuestGift_Kind_OTHER;
    put_text(out.name, (std::to_string(r.amount) + " points with the Cityguard").c_str());
}

int lesson_exp(Character player, const QuestReward &r)
{
    return r.amount * Conversation::stronghold_exp_per_pt(player);
}

void give_lesson(Character player, const QuestReward &r)
{
    player.give_exp(lesson_exp(player, r), 0, -1);
}

void show_lesson(Character player, const QuestReward &r, merc_QuestGift &out)
{
    out.kind = merc_QuestGift_Kind_EXPERIENCE;
    out.amount = (uint32_t)lesson_exp(player, r);
}

constexpr GiftRules exp_gift{.give = give_exp, .show = show_exp};
constexpr GiftRules gold_gift{.give = give_gold, .show = show_gold};
constexpr GiftRules item_gift{.give = give_item, .show = show_item, .slots = item_slots};
constexpr GiftRules skill_gift{.give = give_skill, .show = show_skill};
constexpr GiftRules points_gift{.give = give_points, .show = show_points};
constexpr GiftRules lesson_gift{.give = give_lesson, .show = show_lesson};

} // namespace

int skill_taught(Character player, const QuestReward &r)
{
    const bool templar = (player->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR)) != 0;
    const bool both = (player->kindred & KIN_SEYAN_DU) != 0;
    const int second = r.amount;

    if (!(templar && second) && !player->skill[r.what][ST_BARE]) {
        return r.what;
    }
    return second && (templar || both) && !player->skill[second][ST_BARE] ? second : 0;
}

const GiftRules &gift_rules(QuestGift gift)
{
    static constexpr const GiftRules *rows[] = {&exp_gift,   &gold_gift,   &item_gift,
                                                &skill_gift, &points_gift, &lesson_gift}; /* QuestGift's order */

    return *rows[(int)gift];
}
