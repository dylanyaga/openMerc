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
 * A character's values that experience raises (stat.h).
 */
#include "core/server.h"
#include "Common/creature_experience.h"
#include "Common/raise_cost.h"
#include "game/characters/stat.h"

bool Stat::raise(Character c) const
{
    int p, v;

    v = bare(c);

    if (!v || v >= maximum(c)) {
        return false;
    }

    p = cost(v, difficulty(c));
    if (p > c->points) {
        return false;
    }

    c->points -= p;
    set_bare(c, v + 1);

    c.update();
    return true;
}

bool Stat::lower(Character c) const
{
    int p, v;

    if (bare(c) < 11) {
        return false;
    }

    set_bare(c, bare(c) - 1);

    v = bare(c);

    p = cost(v, difficulty(c));

    c->points_tot -= p;

    c.update();
    return true;
}

int Stat::bare(Character c) const
{
    return get(c, index, ST_BARE);
}

int Stat::maximum(Character c) const
{
    return get(c, index, ST_MAX);
}

int Stat::difficulty(Character c) const
{
    return get(c, index, ST_DIFFICULTY);
}

void Stat::set_bare(Character c, int v) const
{
    set(c, index, v);
}

namespace {

int hp_get(Character c, int, int part)
{
    return c->hp[part];
}

void hp_set(Character c, int, int v)
{
    c->hp[ST_BARE] = v;
}

int end_get(Character c, int, int part)
{
    return c->end[part];
}

void end_set(Character c, int, int v)
{
    c->end[ST_BARE] = v;
}

int mana_get(Character c, int, int part)
{
    return c->mana[part];
}

void mana_set(Character c, int, int v)
{
    c->mana[ST_BARE] = v;
}

int attrib_get(Character c, int index, int part)
{
    return c->attrib[index][part];
}

void attrib_set(Character c, int index, int v)
{
    c->attrib[index][ST_BARE] = v;
}

int skill_get(Character c, int index, int part)
{
    return c->skill[index][part];
}

void skill_set(Character c, int index, int v)
{
    c->skill[index][ST_BARE] = v;
}

} // namespace

const Stat hp_stat{hp_get, hp_set, RaiseCost::hp};
const Stat end_stat{end_get, end_set, RaiseCost::end};
const Stat mana_stat{mana_get, mana_set, RaiseCost::mana};

Stat attrib_stat(int a)
{
    return {attrib_get, attrib_set, RaiseCost::attrib, a};
}

Stat skill_stat(int sk)
{
    return {skill_get, skill_set, RaiseCost::skill, sk};
}

int experience_worth(const character &c)
{
    CreatureValues v;

    for (int n = 0; n < MAXATTRIB; n++) {
        v.attrib[n] = c.attrib[n][ST_BARE];
    }
    for (int n = 0; n < MAXSKILL; n++) {
        v.skill[n] = c.skill[n][ST_BARE];
    }
    v.hp = c.hp[ST_BARE];
    v.end = c.end[ST_BARE];
    v.mana = c.mana[ST_BARE];
    return (int)creature_experience(v);
}

int placed_npc_worth(character c)
{
    for (const int sk : {SK_PERCEPT, SK_STEALTH, SK_LOCK}) {
        c.skill[sk][ST_BARE] = 0;
    }
    return experience_worth(c);
}
