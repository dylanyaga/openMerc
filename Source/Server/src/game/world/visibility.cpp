/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Sight and movement maps (visibility.h); moved here from helper.cpp. */

#include <string.h>
#include <strings.h>

#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"

void Visibility::init(void)
{
    views_.assign(MAXCHARS, View{});
    memset(shared_, 0, sizeof(shared_));
    visi_ = nullptr;
    ox_ = oy_ = 0;
    hits_ = misses_ = 0;
}

const Visibility::View &Visibility::view(Character c) const
{
    return views_[c.nr()];
}

/* switch to the shared map; its spot is forgotten when a character's map
   was in use */
inline void Visibility::use_shared(void)
{
    if (visi_ != shared_) {
        visi_ = shared_;
        ox_ = oy_ = 0;
    }
}

inline void Visibility::add_vis(int x, int y, int v)
{
    if (!visi_[(x - ox_ + 20) + (y - oy_ + 20) * 40]) {
        visi_[(x - ox_ + 20) + (y - oy_ + 20) * 40] = v;
    }
}

bool Visibility::Sight::passes(int x, int y) const
{
    int m;

    if (x <= 0 || x >= MAPX || y <= 0 || y >= MAPY) {
        return false;
    }

    m = XY2M(x, y);

    if (monster_) {
        if (Tile(m)->flags & (MF_SIGHTBLOCK | MF_NOMONST)) {
            return false;
        }
    } else {
        if (Tile(m)->flags & MF_SIGHTBLOCK) {
            return false;
        }
    }
    if (Tile(m)->it && (Item(Tile(m)->it)->flags & IF_SIGHTBLOCK)) {
        return false;
    }

    return true;
}

bool Visibility::Walk::passes(int x, int y) const
{
    int m;

    if (x <= 0 || x >= MAPX || y <= 0 || y >= MAPY) {
        return false;
    }

    m = XY2M(x, y);

    if (Tile(m)->flags & MF_MOVEBLOCK) {
        return false;
    }

    if (Tile(m)->it && (Item(Tile(m)->it)->flags & IF_MOVEBLOCK)) {
        return false;
    }

    return true;
}

inline bool Visibility::Reach::reaches(const Visibility &vis, int x, int y, int ring) const
{
    if (!passes(x, y)) {
        return false;
    }

    const char *visi = vis.visi_;
    x = x - vis.ox_ + 20;
    y = y - vis.oy_ + 20;

    if (visi[(x + 1) + (y) * 40] == ring) {
        return true;
    }
    if (visi[(x - 1) + (y) * 40] == ring) {
        return true;
    }
    if (visi[(x) + (y + 1) * 40] == ring) {
        return true;
    }
    if (visi[(x) + (y - 1) * 40] == ring) {
        return true;
    }
    if (visi[(x + 1) + (y + 1) * 40] == ring) {
        return true;
    }
    if (visi[(x + 1) + (y - 1) * 40] == ring) {
        return true;
    }
    if (visi[(x - 1) + (y + 1) * 40] == ring) {
        return true;
    }
    if (visi[(x - 1) + (y - 1) * 40] == ring) {
        return true;
    }

    return false;
}

inline int Visibility::check_vis(int x, int y) const
{
    int best = 99;

    x = x - ox_ + 20;
    y = y - oy_ + 20;

    if (visi_[(x + 1) + (y + 0) * 40] && visi_[(x + 1) + (y + 0) * 40] < best) {
        best = visi_[(x + 1) + (y + 0) * 40];
    }
    if (visi_[(x - 1) + (y + 0) * 40] && visi_[(x - 1) + (y + 0) * 40] < best) {
        best = visi_[(x - 1) + (y + 0) * 40];
    }
    if (visi_[(x + 0) + (y + 1) * 40] && visi_[(x + 0) + (y + 1) * 40] < best) {
        best = visi_[(x + 0) + (y + 1) * 40];
    }
    if (visi_[(x + 0) + (y - 1) * 40] && visi_[(x + 0) + (y - 1) * 40] < best) {
        best = visi_[(x + 0) + (y - 1) * 40];
    }
    if (visi_[(x + 1) + (y + 1) * 40] && visi_[(x + 1) + (y + 1) * 40] < best) {
        best = visi_[(x + 1) + (y + 1) * 40];
    }
    if (visi_[(x + 1) + (y - 1) * 40] && visi_[(x + 1) + (y - 1) * 40] < best) {
        best = visi_[(x + 1) + (y - 1) * 40];
    }
    if (visi_[(x - 1) + (y + 1) * 40] && visi_[(x - 1) + (y + 1) * 40] < best) {
        best = visi_[(x - 1) + (y + 1) * 40];
    }
    if (visi_[(x - 1) + (y - 1) * 40] && visi_[(x - 1) + (y - 1) * 40] < best) {
        best = visi_[(x - 1) + (y - 1) * 40];
    }

    if (best == 99) {
        return 0;
    } else {
        return best;
    }
}

void Visibility::Reach::fill(Visibility &v, int _fx, int _fy, int maxdist) const
{
    int xc, yc, x, y, dist;

    bzero(v.visi_, sizeof(char) * SIZE * SIZE);

    v.ox_ = _fx;
    v.oy_ = _fy;
    xc = _fx;
    yc = _fy;

    v.add_vis(_fx, _fy, 1);

    for (dist = 1; dist < maxdist + 1; dist++) {
        for (x = xc - dist; x <= xc + dist; x++) {
            if (reaches(v, x, yc - dist, dist)) {
                v.add_vis(x, yc - dist, dist + 1);
            }
            if (reaches(v, x, yc + dist, dist)) {
                v.add_vis(x, yc + dist, dist + 1);
            }
        }
        for (y = yc - dist + 1; y <= yc + dist - 1; y++) {
            if (reaches(v, xc - dist, y, dist)) {
                v.add_vis(xc - dist, y, dist + 1);
            }
            if (reaches(v, xc + dist, y, dist)) {
                v.add_vis(xc + dist, y, dist + 1);
            }
        }
    }
}

void Visibility::reset_go(int xc, int yc)
{
    int x, y, cn;

    for (y = max(0, yc - 18); y < min(MAPY - 1, yc + 18); y++) {
        for (x = max(0, xc - 18); x < min(MAPX - 1, xc + 18); x++) {
            if ((cn = Tile::at(x, y)->ch) != 0) {
                views_[cn].x = views_[cn].y = 0;
            }
        }
    }

    ox_ = oy_ = 0;
}

int Visibility::can_see(Character c, int _fx, int _fy, int tx, int ty, int maxdist)
{
    if (!c) {
        return can_see_from(_fx, _fy, tx, ty, maxdist);
    }

    int tmp;
    unsigned long long prof;
    View &v = views_[c.nr()];

    prof = game().profiler.start();

    visi_ = v.vis;
    if (_fx != v.x || _fy != v.y) {
        Sight((c->kindred & KIN_MONSTER) && !c.has(CF_USURP | CF_THRALL)).fill(*this, _fx, _fy, maxdist);
        v.x = _fx;
        v.y = _fy;
        misses_++;
    } else {
        hits_++;
        ox_ = _fx;
        oy_ = _fy;
    }

    tmp = check_vis(tx, ty);

    game().profiler.stop(16, prof);

    return tmp;
}

int Visibility::can_see_from(int _fx, int _fy, int tx, int ty, int maxdist)
{
    int tmp;
    unsigned long long prof;

    prof = game().profiler.start();

    use_shared();
    if (ox_ != _fx || oy_ != _fy) {
        Sight(false).fill(*this, _fx, _fy, maxdist);
    }

    tmp = check_vis(tx, ty);

    game().profiler.stop(16, prof);

    return tmp;
}

int Visibility::can_go(int _fx, int _fy, int tx, int ty)
{
    int tmp;
    unsigned long long prof;

    prof = game().profiler.start();

    use_shared();
    if (ox_ != _fx || oy_ != _fy) {
        Walk().fill(*this, _fx, _fy, 15);
    }
    tmp = check_vis(tx, ty);

    game().profiler.stop(17, prof);

    return tmp;
}
