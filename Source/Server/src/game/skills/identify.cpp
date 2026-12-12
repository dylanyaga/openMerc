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
 * What identifying shows (the Identify spell, game/skills/spell/identify/):
 * Item::identify_to and Character::identify_to.
 */
#include "core/server.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

const char *at_name[5] = {"Braveness", "Willpower", "Intuition", "Agility", "Strength"};

void Item::identify_to(Character cn, int look) const
{
    Item in = *this;
    int n;

    // if (!look) {
    cn.log(1, "%s:\n", in->name);
    // }
    cn.log(1, "Stat         Mod0 Mod1 Min\n");
    for (n = 0; n < MAXATTRIB; n++) {
        if (!in->attrib[n][IB_WORN] && !in->attrib[n][IB_ACTIVE] && !in->attrib[n][IB_REQUIRED]) {
            continue;
        }
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", at_name[n], in->attrib[n][IB_WORN], in->attrib[n][IB_ACTIVE],
               in->attrib[n][IB_REQUIRED]);
    }

    if (in->hp[IB_WORN] || in->hp[IB_ACTIVE] || in->hp[IB_REQUIRED]) {
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", "Hitpoints", in->hp[IB_WORN], in->hp[IB_ACTIVE], in->hp[IB_REQUIRED]);
    }

    if (in->end[IB_WORN] || in->end[IB_ACTIVE] || in->end[IB_REQUIRED]) {
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", "Endurance", in->end[IB_WORN], in->end[IB_ACTIVE], in->end[IB_REQUIRED]);
    }

    if (in->mana[IB_WORN] || in->mana[IB_ACTIVE] || in->mana[IB_REQUIRED]) {
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", "Mana", in->mana[IB_WORN], in->mana[IB_ACTIVE], in->mana[IB_REQUIRED]);
    }

    for (n = 0; n < MAXSKILL; n++) {
        if (!in->skill[n][IB_WORN] && !in->skill[n][IB_ACTIVE] && !in->skill[n][IB_REQUIRED]) {
            continue;
        }
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", skill_table[n].name, in->skill[n][IB_WORN], in->skill[n][IB_ACTIVE],
               in->skill[n][IB_REQUIRED]);
    }

    if (in->weapon[0] || in->weapon[1]) {
        cn.log(1, "%-12.12s %+4d %+4d\n", "Weapon", in->weapon[0], in->weapon[1]);
    }
    if (in->armor[0] || in->armor[1]) {
        cn.log(1, "%-12.12s %+4d %+4d\n", "Armor", in->armor[0], in->armor[1]);
    }
    if (in->light[0] || in->light[1]) {
        cn.log(1, "%-12.12s %+4d %+4d\n", "Light", in->light[0], in->light[1]);
    }

    if (in->power) {
        cn.log(1, "%-12.12s %+4d", "Power", in->power);
    }

    if (in->min_rank) {
        cn.log(1, "%-12.12s %+4d", "Min. Rank", in->min_rank);
    }
}

void Character::identify_to(Character cn) const
{
    Character co = *this;
    int n, flag = 0, n1 = -1, n2 = -1;

    cn.log(1, "%s:\n", co->name);
    cn.log(1, " \n");
    for (auto [slot, it] : co.spells()) {
        cn.log(1, "%s for %dm %ds power of %d\n", it->name, it->active / minutes(1), (it->active / 18) % 60, it->power);
        flag = 1;
    }
    if (!flag) {
        cn.log(1, "No spells active.\n");
    }
    cn.log(1, " \n");

    for (n = 0; n < MAXSKILL; n++) {
        if (co->skill[n][ST_BARE] && n1 == -1) {
            n1 = n;
        } else if (co->skill[n][ST_BARE] && n2 == -1) {
            n2 = n;
        }

        if (n1 != -1 && n2 != -1) {
            cn.log(1, "%-12.12s %3d/%3d  !  %-12.12s %3d/%3d\n", skill_table[n1].name, co->skill[n1][ST_BARE],
                   co->skill[n1][ST_TOTAL], skill_table[n2].name, co->skill[n2][ST_BARE], co->skill[n2][ST_TOTAL]);
            n1 = -1;
            n2 = -1;
        }
    }

    if (n1 != -1) {
        cn.log(1, "%-12.12s %3d/%3d\n", skill_table[n1].name, co->skill[n1][ST_BARE], co->skill[n1][ST_TOTAL]);
    }

    cn.log(1, "%-12.12s %3d/%3d  !  %-12.12s %3d/%3d\n", at_name[0], co->attrib[0][ST_BARE], co->attrib[0][ST_TOTAL],
           at_name[1], co->attrib[1][ST_BARE], co->attrib[1][ST_TOTAL]);
    cn.log(1, "%-12.12s %3d/%3d  !  %-12.12s %3d/%3d\n", at_name[2], co->attrib[2][ST_BARE], co->attrib[2][ST_TOTAL],
           at_name[3], co->attrib[3][ST_BARE], co->attrib[3][ST_TOTAL]);
    cn.log(1, "%-12.12s %3d/%3d\n", at_name[4], co->attrib[4][ST_BARE], co->attrib[4][ST_TOTAL]);

    cn.log(1, " \n");
}
