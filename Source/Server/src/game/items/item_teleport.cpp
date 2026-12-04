/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Teleports, the labyrinth, ladders, the Seyan'Du portal and explorer points. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/area.h"
#include "game/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"

void Character::finish_labyrinth(int nr, int exp) const
{
    Character cn = *this;
    int n, in2;

    if (cn->data[CHD_GORGE] < nr) {
        cn->data[CHD_GORGE] = nr;
        cn.log(0, "You have solved the %d%s%s%s%s part of the Labyrinth.\n", nr, nr == 1 ? "st" : "",
               nr == 2 ? "nd" : "", nr == 3 ? "rd" : "", nr >= 4 ? "th" : "");

        cn.give_exp(exp, 0, -1);
        chlog(cn.nr(), "Solved Labyrinth Part %d", nr);
    }
    if ((in2 = cn->citem) && !(in2 & 0x80000000) && (Item(in2)->flags & IF_LABYDESTROY)) {
        cn->citem = 0;
        Item(in2)->used = USE_EMPTY;
        cn.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }
    for (n = 0; n < MAXINV; n++) {
        if ((in2 = cn->item[n]) && (Item(in2)->flags & IF_LABYDESTROY)) {
            cn->item[n] = 0;
            Item(in2)->used = USE_EMPTY;
            cn.log(1, "Your %s vanished.\n", Item(in2)->reference);
        }
    }
    for (n = 0; n < MAXWORN; n++) {
        if ((in2 = cn->worn[n]) && (Item(in2)->flags & IF_LABYDESTROY)) {
            cn->worn[n] = 0;
            Item(in2)->used = USE_EMPTY;
            cn.log(1, "Your %s vanished.\n", Item(in2)->reference);
        }
    }

    for (n = 0; n < MAXSPELL; n++) {
        if ((in2 = cn->spell[n])) {
            cn->spell[n] = 0;
            Item(in2)->used = USE_EMPTY;
            cn.log(1, "Your %s vanished.\n", Item(in2)->name);
        }
    }

    fx_add_effect(FX_GOODMAGIC, 0, cn->x, cn->y, 0);
    cn.transfer_to(512, 512);
    fx_add_effect(FX_GOODMAGIC, 0, cn->x, cn->y, 0);

    cn->temple_x = cn->tavern_x = cn->x;
    cn->temple_y = cn->tavern_y = cn->y;
}

int Character::use_labtransfer(int nr, int exp) const
{
    Character cn = *this;
    int x, y, co;

    for (y = 159; y < 179; y++) {
        for (x = 164; x <= 184; x++) {
            if ((co = Tile(x + y * MAPX)->ch) && (Character(co)->flags & (CF_PLAYER | CF_LABKEEPER))) {
                cn.log(0, "Sorry, the area is still busy. %s is there.\n", Character(co)->name);
                chlog(cn.nr(), "Sorry, the area is still busy. %s is there", Character(co)->name);
                return 0;
            }
        }
    }

    switch (nr) {
    case 1:
        co = Npc::spawn(CT_GROLMWARRIOR, 0).nr();
        break; // grolms
    case 2:
        co = Npc::spawn(CT_LIZARDWARRIOR, 0).nr();
        break; // lizard
    case 3:
        co = Npc::spawn(CT_SPELLCASTER, 0).nr();
        break; // spellcaster
    case 4:
        co = Npc::spawn(CT_KNIGHT, 0).nr();
        break; // knight
    case 5:
        co = Npc::spawn(CT_UNDEAD, 0).nr();
        break; // undead
    case 6:
        co = Npc::spawn(CT_SKELETON, 0).nr();
        break; // light&dark
    case 7:
        co = Npc::spawn(CT_GOLEM_LAB7, 0).nr();
        break; // underwater
    case 8:
        co = Npc::spawn(CT_GOLEM_LAB8, 0).nr();
        break; // forest / golem
    case 9:
        co = Npc::spawn(CT_LIBRARIAN, 0).nr();
        break; // riddle
    case 10:
        co = Npc::spawn(CT_ICEGARGOYLE, 0).nr();
        break; // seasons
    default:
        cn.log(0, "Sorry, could not determine which enemy to send you.\n");
        chlog(cn.nr(), "Sorry, could not determine which enemy to send you");
        return 0;
    }

    if (!co) {
        cn.log(0, "Sorry, could not create your enemy.\n");
        chlog(cn.nr(), "Sorry, could not create your enemy");
        return 0;
    }

    if (!Character(co).place_at(174, 172)) {
        cn.log(0, "Sorry, could not place your enemy.\n");
        chlog(cn.nr(), "Sorry, could not place your enemy");
        Character(co).destroy_items();
        Character(co)->used = USE_EMPTY;
        return 0;
    }

    Character(co)->data[NPD_DIEAT] = globals()->ticker + 5 * 60 * TICKS; // die in two minutes if not otherwise
    Character(co)->data[NPD_FIGHTMODE] = 0;                              // do not interfere in fights
    Character(co)->data[NPD_FRUST] = 0;                                  // no walking around
    Character(co)->data[NPD_ATTACKGROUP1ST] = 0;                         // don't attack anyone
    Character(co)->data[CHD_ENEMY1ST] = 0;                               // no enemies

    Character(co)->data[0] = cn.nr(); // person to make solve
    Character(co)->data[1] = nr;      // labnr
    Character(co)->data[2] = exp;     // exp plr is supposed to get
    Character(co)->flags |= CF_LABKEEPER | CF_NOSLEEP;
    Character(co)->flags &= ~CF_RESPAWN;

    Character(co).make_enemy(cn, 1); // make him attack the solver

    if (!cn.transfer_to(174, 166)) {
        cn.log(0, "Sorry, could not transfer you to your enemy.\n");
        chlog(cn.nr(), "Sorry, could not transfer you to your enemy");
        Character(co).destroy_items();
        Character(co)->used = USE_EMPTY;
        return 0;
    }
    chlog(cn.nr(), "Entered Labkeeper room");

    return 1;
}

void Character::use_labtransfer2(Character co) const
{
    Character cn = *this;
    int cc;

    if (cn.is_companion() && (cc = cn->data[CHD_MASTER]) == co->data[0]) {
        Character(cc).log(0, "Your Companion killed your enemy.\n");
        Character(cc).finish_labyrinth(co->data[1], co->data[2]);
        cn.transfer_to(512, 512);
        chlog(cc, "Labkeeper room solved by GC");
        return;
    }
    if (co->data[0] != cn.nr()) {
        cn.log(0, "Sorry, this killing does not count, as you're not the designated killer.\n");
        chlog(cn.nr(), "Sorry, this killing does not count, as you're not the designated killer");
        return;
    }
    cn.finish_labyrinth(co->data[1], co->data[2]);
    chlog(cn.nr(), "Solved Labkeeper Room");

    if ((cc = cn->data[CHD_COMPANION]) && (Character(cc).sane() && !Character(cc).is_player()) &&
        Character(cc).is_companion()) // transfer GC as well
    {
        Character(cc).transfer_to(512, 512);
    }
}

static int is_nolab_item(int in)
{
    if (!Item(in).sane()) {
        return 0;
    }

    switch (Item(in)->temp) {
    case IT_TAVERNSCROLL:   // tavern scroll
    case IT_LAGSCROLL:      // lag scroll
    case IT_GORNSCROLL:     // gorn scroll
    case IT_FORESTSCROLL:   // forest scroll
    case IT_STAFFERSSCROLL: // staffers corner scroll
    case IT_INNSCROLL:      // inn scroll
    case IT_ARENASCROLL:    // arena scroll
        return 1;
    default:
        return 0;
    }
}

int TeleportKind::use(Character c, Item it) const
{
    int n, in2;

    if (!c) {
        return 1;
    }
    if (it->flags & IF_USEACTIVATE && !(it->active)) {
        return 1;
    }

    if ((in2 = c->citem) && is_nolab_item(in2)) {
        c->citem = 0;
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }

    for (n = 0; n < MAXINV; n++) {
        if ((in2 = c->item[n]) && is_nolab_item(in2)) {
            c->item[n] = 0;
            Item(in2)->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", Item(in2)->reference);
        }
    }

    for (n = 0; n < MAXSPELL; n++) {
        if ((in2 = c->spell[n]) && (Item(in2)->temp == SK_RECALL)) {
            c->spell[n] = 0;
            Item(in2)->used = USE_EMPTY;
        }
    }

    if (it.data(IDD_TELE_LAB)) // lab-solved teleport
    {
        return c.use_labtransfer(it.data(IDD_TELE_LAB), it.data(IDD_TELE_LABEXP));
    } else {
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        c.transfer_to(it.data(IDD_TELE_X), it.data(IDD_TELE_Y));
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    }

    return 1;
}

int TeleportScrollKind::use(Character c, Item it) const
{
    if (!c) {
        return 1;
    }

    chlog(c.nr(), "Used teleport scroll to %d,%d (%s)", it.data(IDD_TSCROLL_X), it.data(IDD_TSCROLL_Y),
          get_area_m(it.data(IDD_TSCROLL_X), it.data(IDD_TSCROLL_Y), 0));

    if (it.data(IDD_TSCROLL_LAGTIME) &&
        it.data(IDD_TSCROLL_LAGTIME) + TICKS * 60 * 4 < (unsigned int)globals()->ticker) {
        chlog(c.nr(), "Lag Scroll Time Difference: %d ticks (%.2fs)", globals()->ticker - it.data(IDD_TSCROLL_LAGTIME),
              (globals()->ticker - it.data(IDD_TSCROLL_LAGTIME)) / (double)TICKS);

        c.log(0, "Sorry, this lag scroll was too old. You need to use it four minutes after lagging out or earlier!\n");

        return 1;
    }

    Item recall = Item::create(IT_BLANK);
    if (!recall) {
        xlog("god_create_item failed in teleport2");
        return 0;
    }

    strcpy(recall->name, "Teleport");
    recall->flags |= IF_SPELL;
    recall->sprite[1] = 90;
    recall->duration = recall->active = 180;
    recall->temp = SK_RECALL;
    recall->power = it->power;
    recall.set_data(IDD_RECALL_X, it.data(IDD_TSCROLL_X));
    recall.set_data(IDD_RECALL_Y, it.data(IDD_TSCROLL_Y));

    if (!c.add_spell(recall)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", recall->name);
        return 0;
    }
    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    return 1;
}

int LabyrinthKind::use(Character c, Item it) const
{
    int n, in2, flag = 0;

    if ((in2 = c->citem) && is_nolab_item(in2)) {
        c->citem = 0;
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }

    for (n = 0; n < MAXINV; n++) {
        if ((in2 = c->item[n]) && is_nolab_item(in2)) {
            c->item[n] = 0;
            Item(in2)->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", Item(in2)->reference);
        }
    }

    for (n = 0; n < MAXSPELL; n++) {
        if ((in2 = c->spell[n]) && (Item(in2)->temp == SK_RECALL)) {
            c->spell[n] = 0;
            Item(in2)->used = USE_EMPTY;
        }
    }

    switch (c.data(CHD_GORGE)) {
    case 0:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(64, 56);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 1:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(95, 207);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 2:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(74, 240);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 3:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(37, 370);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 4:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(114, 390);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 5:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(28, 493);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 6:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(24, 534);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 7:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(118, 667);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 8:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(63, 720);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 9:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(53, 838);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        break;
    case 10:
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        flag = c.transfer_to(33, 597);
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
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

int LadderKind::use(Character c, Item it) const
{
    c.transfer_to(it->x + it.data(IDD_LADDER_DX), it->y + it.data(IDD_LADDER_DY));

    return 1;
}

/* out of the labyrinth */
int MagicPortalKind::use(Character c, Item it) const
{
    int n, in2;

    if (!c) {
        return 1;
    }
    if (it->flags & IF_USEACTIVATE && !(it->active)) {
        return 1;
    }

    if ((in2 = c->citem) && is_nolab_item(in2)) {
        c->citem = 0;
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }

    for (n = 0; n < MAXINV; n++) {
        if ((in2 = c->item[n]) && is_nolab_item(in2)) {
            c->item[n] = 0;
            Item(in2)->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", Item(in2)->reference);
        }
    }

    for (n = 0; n < MAXSPELL; n++) {
        if ((in2 = c->spell[n]) && (Item(in2)->temp == SK_RECALL)) {
            c->spell[n] = 0;
            Item(in2)->used = USE_EMPTY;
        }
    }

    fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    c.transfer_to(it.data(IDD_TELE_X), it.data(IDD_TELE_Y));
    fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);

    if ((in2 = c->citem) && !(in2 & 0x80000000) && (Item(in2)->flags & IF_LABYDESTROY)) {
        c->citem = 0;
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }
    for (n = 0; n < MAXINV; n++) {
        if ((in2 = c->item[n]) && (Item(in2)->flags & IF_LABYDESTROY)) {
            c->item[n] = 0;
            Item(in2)->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", Item(in2)->reference);
        }
    }
    for (n = 0; n < MAXWORN; n++) {
        if ((in2 = c->worn[n]) && (Item(in2)->flags & IF_LABYDESTROY)) {
            c->worn[n] = 0;
            Item(in2)->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", Item(in2)->reference);
        }
    }

    if (c->kindred & KIN_PURPLE) {
        c->temple_x = c->tavern_x = 558;
        c->temple_y = c->tavern_y = 542;
    } else if (c->flags & CF_STAFF) {
        c->temple_x = c->tavern_x = 813;
        c->temple_y = c->tavern_y = 165;
    } else {
        c->temple_x = c->tavern_x = 512;
        c->temple_y = c->tavern_y = 512;
    }

    return 1;
}

int SeyanPortalKind::use(Character c, Item it) const
{
    int in2, n;

    if (!c) {
        return 0;
    }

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
        Item(in2).set_data(IDD_SEYANSWORD_OWNER, c.nr());
    }

    if ((in2 = c->citem) && !(in2 & 0x80000000) && (Item(in2)->flags & IF_LABYDESTROY)) {
        c->citem = 0;
        Item(in2)->used = USE_EMPTY;
        c.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }
    for (n = 0; n < MAXINV; n++) {
        if ((in2 = c->item[n]) && (Item(in2)->flags & IF_LABYDESTROY)) {
            c->item[n] = 0;
            Item(in2)->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", Item(in2)->reference);
        }
    }
    for (n = 0; n < MAXWORN; n++) {
        if ((in2 = c->worn[n]) && (Item(in2)->flags & IF_LABYDESTROY)) {
            c->worn[n] = 0;
            Item(in2)->used = USE_EMPTY;
            c.log(1, "Your %s vanished.\n", Item(in2)->reference);
        }
    }

    fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    c.transfer_to(it.data(IDD_TELE_X), it.data(IDD_TELE_Y));
    fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);

    return 1;
}

int ExplorerPointKind::use(Character c, Item it) const
{
    int exp;

    if (!(c.data(CHD_EXPLORE1ST + 0) & it->data[IDD_EXPLORE_FLAGS1ST]) &&
        !(c.data(CHD_EXPLORE1ST + 1) & it->data[IDD_EXPLORE_FLAGS1ST + 1]) &&
        !(c.data(CHD_EXPLORE1ST + 2) & it->data[IDD_EXPLORE_FLAGS1ST + 2]) &&
        !(c.data(CHD_EXPLORE1ST + 3) & it->data[IDD_EXPLORE_FLAGS1ST + 3])) {
        c->data[CHD_EXPLORE1ST + 0] |= it.data(IDD_EXPLORE_FLAGS1ST);
        c->data[CHD_EXPLORE1ST + 1] |= it.data(IDD_EXPLORE_FLAGS1ST + 1);
        c->data[CHD_EXPLORE1ST + 2] |= it.data(IDD_EXPLORE_FLAGS1ST + 2);
        c->data[CHD_EXPLORE1ST + 3] |= it.data(IDD_EXPLORE_FLAGS1ST + 3);

        c.log(0, "You found a new exploration point!\n");
        c->luck += 10;

        exp = it.data(IDD_EXPLORE_EXP) / 2 + RANDOM(it.data(IDD_EXPLORE_EXP)); // some randomness
        exp = min(c->points_tot / 10, exp);                                    // not more than 10% of total experience
        exp += RANDOM(exp / 10 + 1); // some more randomness (needs +1 to avoid division by zero)

        xlog("exp point giving %d (%d) exp, char has %d exp", exp, it.data(IDD_EXPLORE_EXP), c->points_tot);
        c.give_exp(exp, 0, -1);

    } else {
        c.log(1, "Hmm. Seems somewhat familiar. You've been here before...\n");
    }

    return 1;
}
