/*
 * A character's values that experience raises (stat.h).
 */
#include "core/server.h"
#include "core/raise_cost.h"
#include "game/stat.h"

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

int HpStat::bare(Character c) const
{
    return c->hp[ST_BARE];
}

int HpStat::maximum(Character c) const
{
    return c->hp[ST_MAX];
}

int HpStat::difficulty(Character c) const
{
    return c->hp[ST_DIFFICULTY];
}

void HpStat::set_bare(Character c, int v) const
{
    c->hp[ST_BARE] = v;
}

int HpStat::cost(int v, int difficulty) const
{
    return RaiseCost::hp(v, difficulty);
}

int EndStat::bare(Character c) const
{
    return c->end[ST_BARE];
}

int EndStat::maximum(Character c) const
{
    return c->end[ST_MAX];
}

int EndStat::difficulty(Character c) const
{
    return c->end[ST_DIFFICULTY];
}

void EndStat::set_bare(Character c, int v) const
{
    c->end[ST_BARE] = v;
}

int EndStat::cost(int v, int difficulty) const
{
    return RaiseCost::end(v, difficulty);
}

int ManaStat::bare(Character c) const
{
    return c->mana[ST_BARE];
}

int ManaStat::maximum(Character c) const
{
    return c->mana[ST_MAX];
}

int ManaStat::difficulty(Character c) const
{
    return c->mana[ST_DIFFICULTY];
}

void ManaStat::set_bare(Character c, int v) const
{
    c->mana[ST_BARE] = v;
}

int ManaStat::cost(int v, int difficulty) const
{
    return RaiseCost::mana(v, difficulty);
}

int AttribStat::bare(Character c) const
{
    return c->attrib[a_][ST_BARE];
}

int AttribStat::maximum(Character c) const
{
    return c->attrib[a_][ST_MAX];
}

int AttribStat::difficulty(Character c) const
{
    return c->attrib[a_][ST_DIFFICULTY];
}

void AttribStat::set_bare(Character c, int v) const
{
    c->attrib[a_][ST_BARE] = v;
}

int AttribStat::cost(int v, int difficulty) const
{
    return RaiseCost::attrib(v, difficulty);
}

int SkillStat::bare(Character c) const
{
    return c->skill[sk_][ST_BARE];
}

int SkillStat::maximum(Character c) const
{
    return c->skill[sk_][ST_MAX];
}

int SkillStat::difficulty(Character c) const
{
    return c->skill[sk_][ST_DIFFICULTY];
}

void SkillStat::set_bare(Character c, int v) const
{
    c->skill[sk_][ST_BARE] = v;
}

int SkillStat::cost(int v, int difficulty) const
{
    return RaiseCost::skill(v, difficulty);
}
