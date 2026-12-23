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
 * Item kinds (game/items/kinds/item_kind.h): portals, teleports and ladders.
 */
#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/world/area.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"

static int teleport_use(Character c, Item it)
{
    int in2;
    if (it->flags & IF_USEACTIVATE && !(it->active)) {
        return 1;
    }

    if ((in2 = c.hand().item().nr()) && is_nolab_item(in2)) {
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }

    for (auto [slot, item] : c.inventory()) {
        if (is_nolab_item(item.nr())) {
            c->item[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }

    for (auto [slot, item] : c.spells()) {
        if (item->temp == SK_RECALL) {
            c->spell[slot] = 0;
            item->used = USE_EMPTY;
        }
    }

    if (TeleportData(it).lab()) // lab-solved teleport
    {
        return c.use_labtransfer(TeleportData(it).lab(), TeleportData(it).labexp());
    } else {
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        c.transfer_to(TeleportData(it).x(), TeleportData(it).y());
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
    }

    return 1;
}

static int teleport_scroll_use(Character c, Item it)
{
    chlog(c.nr(), "Used teleport scroll to %d,%d (%s)", TeleScrollData(it).x(), TeleScrollData(it).y(),
          game().areas.names_at(TeleScrollData(it).x(), TeleScrollData(it).y()).c_str());

    if (TeleScrollData(it).lagtime() && TeleScrollData(it).lagtime() + minutes(4) < (unsigned int)globals()->ticker) {
        chlog(c.nr(), "Lag Scroll Time Difference: %d ticks (%.2fs)", globals()->ticker - TeleScrollData(it).lagtime(),
              (globals()->ticker - TeleScrollData(it).lagtime()) / (double)TICKS);

        c.log(0, "Sorry, this lag scroll was too old. You need to use it four minutes after lagging out or earlier!\n");

        return 1;
    }

    Item recall = Item::create_or_log(IT_BLANK, "teleport2");
    if (!recall) {
        return 0;
    }

    copy_text(recall->name, "Teleport");
    recall->flags |= IF_SPELL;
    recall->sprite[1] = 90;
    recall->duration = recall->active = 180;
    recall->temp = SK_RECALL;
    recall->power = it->power;
    RecallData(recall).set_x(TeleScrollData(it).x());
    RecallData(recall).set_y(TeleScrollData(it).y());

    if (!c.add_spell(recall)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", recall->name);
        return 0;
    }
    c.show_effect(FX_CASTERMAGIC);
    c.show_spell_visual(SPELL_VISUAL_RECALL);

    return 1;
}

/* out of the labyrinth */
static int magic_portal_use(Character c, Item it)
{
    int in2;
    if (it->flags & IF_USEACTIVATE && !(it->active)) {
        return 1;
    }

    if ((in2 = c.hand().item().nr()) && is_nolab_item(in2)) {
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }

    for (auto [slot, item] : c.inventory()) {
        if (is_nolab_item(item.nr())) {
            c->item[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }

    for (auto [slot, item] : c.spells()) {
        if (item->temp == SK_RECALL) {
            c->spell[slot] = 0;
            item->used = USE_EMPTY;
        }
    }

    c.show_effect(FX_GOODMAGIC);
    c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
    c.transfer_to(TeleportData(it).x(), TeleportData(it).y());
    c.show_effect(FX_GOODMAGIC);
    c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);

    if ((in2 = c.hand().item().nr()) && (Item(in2)->flags & IF_LABYDESTROY)) {
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }
    for (auto [slot, item] : c.inventory()) {
        if (item->flags & IF_LABYDESTROY) {
            c->item[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }
    for (auto [slot, item] : c.worn()) {
        if (item->flags & IF_LABYDESTROY) {
            c->worn[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }

    if (c->kindred & KIN_PURPLE) {
        c->temple_x = c->tavern_x = 558;
        c->temple_y = c->tavern_y = 542;
    } else if (c.is_staff()) {
        c->temple_x = c->tavern_x = 813;
        c->temple_y = c->tavern_y = 165;
    } else {
        c->temple_x = c->tavern_x = 512;
        c->temple_y = c->tavern_y = 512;
    }

    return 1;
}

static int labyrinth_use(Character c, Item it)
{
    int in2, flag = 0;

    if ((in2 = c.hand().item().nr()) && is_nolab_item(in2)) {
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }

    for (auto [slot, item] : c.inventory()) {
        if (is_nolab_item(item.nr())) {
            c->item[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }

    for (auto [slot, item] : c.spells()) {
        if (item->temp == SK_RECALL) {
            c->spell[slot] = 0;
            item->used = USE_EMPTY;
        }
    }

    switch (c->player.gorge_solved) {
    case 0:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(64, 56);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 1:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(95, 207);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 2:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(74, 240);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 3:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(37, 370);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 4:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(114, 390);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 5:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(28, 493);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 6:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(24, 534);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 7:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(118, 667);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 8:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(63, 720);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 9:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(53, 838);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    case 10:
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        flag = c.transfer_to(33, 597);
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
        break;
    default:
        c.log(0, "You have already solved all existing parts of the labyrinth. Please come back later.\n");
        break;
    }

    if (flag) {
        c->temple_x = c->tavern_x = c->x;
        c->temple_y = c->tavern_y = c->y;
    }

    return 1;
}

static int ladder_use(Character c, Item it)
{
    c.transfer_to(it->x + LadderData(it).dx(), it->y + LadderData(it).dy());

    return 1;
}

static int seyan_portal_use(Character c, Item it)
{
    int in2;
    if (c->kindred & KIN_SEYAN_DU) {
        c.log(0, "You're already Seyan'Du, aren't you?\n");
    } else {
        c.log(0, "The Seyan'Du welcome you among their ranks, %s!\n", c->name);
        if (c->kindred & KIN_MALE) {
            god_racechange(c, CT_SEYANDU_M);
        } else {
            god_racechange(c, CT_SEYANDU_F);
        }

        in2 = Item::create(IT_SEYANSWORD).nr();
        c.take(Item(in2));
        SeyanSwordData(Item(in2)).set_owner(c.nr());
    }

    if ((in2 = c.hand().item().nr()) && (Item(in2)->flags & IF_LABYDESTROY)) {
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }
    for (auto [slot, item] : c.inventory()) {
        if (item->flags & IF_LABYDESTROY) {
            c->item[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }
    for (auto [slot, item] : c.worn()) {
        if (item->flags & IF_LABYDESTROY) {
            c->worn[slot] = 0;
            item->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", item->reference);
        }
    }

    c.show_effect(FX_GOODMAGIC);
    c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
    c.transfer_to(TeleportData(it).x(), TeleportData(it).y());
    c.show_effect(FX_GOODMAGIC);
    c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);

    return 1;
}

static void explorer_point_describe(Character cn, Item it)
{
    int percent;

    percent = min(100u, 100 * (cn->points_tot / 10) / (ExploreData(it).exp() + 1));

    if (percent < 50) {
        cn.log(2, "You sense that it's too early in your career to touch this pole.\n");
    } else if (percent < 70) {
        cn.log(2, "You sense that it's a bit early in your career to touch this pole.\n");
    }
}

static int explorer_point_use(Character c, Item it)
{
    int exp;

    if (!(c->player.explored[0] & ExploreData(it).flags(0)) && !(c->player.explored[1] & ExploreData(it).flags(1)) &&
        !(c->player.explored[2] & ExploreData(it).flags(2)) && !(c->player.explored[3] & ExploreData(it).flags(3))) {
        c->player.explored[0] |= ExploreData(it).flags(0);
        c->player.explored[1] |= ExploreData(it).flags(1);
        c->player.explored[2] |= ExploreData(it).flags(2);
        c->player.explored[3] |= ExploreData(it).flags(3);

        c.log(0, "You found a new exploration point!\n");
        c->luck += 10;

        exp = ExploreData(it).exp() / 2 + RANDOM(ExploreData(it).exp()); // some randomness
        exp = min(c->points_tot / 10, exp);                              // not more than 10% of total experience
        exp += RANDOM(exp / 10 + 1); // some more randomness (needs +1 to avoid division by zero)

        xlog("exp point giving %d (%d) exp, char has %d exp", exp, ExploreData(it).exp(), c->points_tot);
        c.give_exp(exp, 0, -1);

    } else {
        c.log(1, "Hmm. Seems somewhat familiar. You've been here before...\n");
    }

    return 1;
}

namespace {

/* portals, ladders, doors that move you (item_teleport.cpp) */
const UserKind teleport{{.use_by = teleport_use, .nobody = 1}};
/* tavern scroll etc. (item_teleport.cpp) */
const UserKind teleport_scroll{{.use_by = teleport_scroll_use, .nobody = 1}};
/* magic portals out of the labyrinth (item_teleport.cpp) */
const UserKind magic_portal{{.use_by = magic_portal_use, .nobody = 1}};
/* portal into the labyrinth (item_teleport.cpp) */
const UserKind labyrinth{{.use_by = labyrinth_use}};
/* holes and ladders (item_teleport.cpp) */
const UserKind ladder{{.use_by = ladder_use}};
/* Seyan'du portal (item_teleport.cpp) */
const UserKind seyan_portal{{.use_by = seyan_portal_use}};
/* explorer points (item_teleport.cpp) */
const UserKind explorer_point{{.use_by = explorer_point_use, .describe_more = explorer_point_describe}};
} // namespace

const ItemKind &teleport_kind = teleport;
const ItemKind &teleport_scroll_kind = teleport_scroll;
const ItemKind &magic_portal_kind = magic_portal;
const ItemKind &labyrinth_kind = labyrinth;
const ItemKind &ladder_kind = ladder;
const ItemKind &seyan_portal_kind = seyan_portal;
const ItemKind &explorer_point_kind = explorer_point;
