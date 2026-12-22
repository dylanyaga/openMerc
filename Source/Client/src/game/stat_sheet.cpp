/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "core/compat.h"
#include <string.h>
#include <algorithm>
#include <numeric>
#include <tuple>
#include "Common/raise_cost.h"
#include "core/common.h"
#include "core/client.h"
#include "game/stat_sheet.h"
#include "app/client_root.h"

/* the player's own numbers for a stat: its STAT_PARTS parts */
static const int *parts(int stat)
{
    const cplayer &pl = client().world.pl;

    return stat < STAT_HP      ? pl.attrib[stat]
           : stat == STAT_HP   ? pl.hp
           : stat == STAT_END  ? pl.end
           : stat == STAT_MANA ? pl.mana
                               : pl.skill[stat - STAT_SKILL];
}

/* what it costs to raise a stat from value v */
static int cost_from(int stat, int v)
{
    const int *p = parts(stat), hard = p[ST_DIFFICULTY];

    if (v >= p[ST_MAX]) {
        return StatSheet::NEVER;
    }
    return stat < STAT_HP      ? RaiseCost::attrib(v, hard)
           : stat == STAT_HP   ? RaiseCost::hp(v, hard)
           : stat == STAT_END  ? RaiseCost::end(v, hard)
           : stat == STAT_MANA ? RaiseCost::mana(v, hard)
                               : RaiseCost::skill(v, hard);
}

StatSheet::StatSheet(void)
{
    std::iota(order_, order_ + MAXSKILL, 0);
}

/* stable: rows that compare equal (only the unused ones, which are never shown) keep their order */
void StatSheet::sort(void)
{
    std::stable_sort(order_, order_ + MAXSKILL, [](int a, int b) {
        const SkillRow &x = skill_table[a], &y = skill_table[b];
        const bool new_x = !parts(STAT_SKILL + a)[ST_BARE], new_y = !parts(STAT_SKILL + b)[ST_BARE];

        return new_x != new_y ? new_y : x.sortkey != y.sortkey ? x.sortkey < y.sortkey : strcmp(x.name, y.name) < 0;
    });
}

int StatSheet::learned(int *spells) const
{
    int n = 0;

    for (*spells = 0; n < MAXSKILL && parts(STAT_SKILL + order_[n])[ST_BARE]; n++) {
        *spells += skill(n).sortkey == 'R';
    }
    return n;
}

const char *StatSheet::name(int stat)
{
    return stat < STAT_HP      ? attrib_name[stat]
           : stat == STAT_HP   ? "Hitpoints"
           : stat == STAT_END  ? "Endurance"
           : stat == STAT_MANA ? "Mana"
                               : skill_table[stat - STAT_SKILL].name;
}

int StatSheet::bare(int stat) const
{
    return parts(stat)[ST_BARE] + raised_[stat];
}

int StatSheet::total(int stat) const
{
    return parts(stat)[ST_TOTAL] + raised_[stat];
}

int StatSheet::cost(int stat) const
{
    return cost_from(stat, bare(stat));
}

int StatSheet::points_left(void) const
{
    return client().world.pl.points - spent_;
}

void StatSheet::raise(int stat)
{
    const int price = cost(stat);

    if (price <= points_left()) {
        spent_ += price;
        raised_[stat]++;
    }
}

void StatSheet::lower(int stat)
{
    if (raised_[stat]) {
        raised_[stat]--;
        spent_ -= cost(stat); /* what the point taken back had cost */
    }
}

void StatSheet::send(void)
{
    for (int n = 0; n < STATS; n++) {
        const int stat = in_row(n, 0);

        if (raised_[stat]) {
            client().commands.stat(stat, raised_[stat]);
        }
        raised_[stat] = 0;
    }
    spent_ = 0;
}
