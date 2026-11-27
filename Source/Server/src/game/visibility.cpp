/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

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
    ismonster_ = 0;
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

inline int Visibility::check_map_see(int x, int y) const
{
    int m;

    if (x <= 0 || x >= MAPX || y <= 0 || y >= MAPY) {
        return 0;
    }

    m = x + y * MAPX;

    if (ismonster_) {
        if (world.map[m].flags & (MF_SIGHTBLOCK | MF_NOMONST)) {
            return 0;
        }
    } else {
        if (world.map[m].flags & MF_SIGHTBLOCK) {
            return 0;
        }
    }
    if (world.map[m].it && (world.items[world.map[m].it].flags & IF_SIGHTBLOCK)) {
        return 0;
    }

    return 1;
}

inline int Visibility::check_map_go(int x, int y) const
{
    int m;

    if (x <= 0 || x >= MAPX || y <= 0 || y >= MAPY) {
        return 0;
    }

    m = x + y * MAPX;

    if (world.map[m].flags & MF_MOVEBLOCK) {
        return 0;
    }

    if (world.map[m].it && (world.items[world.map[m].it].flags & IF_MOVEBLOCK)) {
        return 0;
    }

    return 1;
}

inline int Visibility::close_vis_see(int x, int y, int v) const
{
    if (!check_map_see(x, y)) {
        return 0;
    }

    x = x - ox_ + 20;
    y = y - oy_ + 20;

    if (visi_[(x + 1) + (y) * 40] == v) {
        return 1;
    }
    if (visi_[(x - 1) + (y) * 40] == v) {
        return 1;
    }
    if (visi_[(x) + (y + 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x) + (y - 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x + 1) + (y + 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x + 1) + (y - 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x - 1) + (y + 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x - 1) + (y - 1) * 40] == v) {
        return 1;
    }

    return 0;
}

inline int Visibility::close_vis_go(int x, int y, int v) const
{
    if (!check_map_go(x, y)) {
        return 0;
    }

    x = x - ox_ + 20;
    y = y - oy_ + 20;

    if (visi_[(x + 1) + (y) * 40] == v) {
        return 1;
    }
    if (visi_[(x - 1) + (y) * 40] == v) {
        return 1;
    }
    if (visi_[(x) + (y + 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x) + (y - 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x + 1) + (y + 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x + 1) + (y - 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x - 1) + (y + 1) * 40] == v) {
        return 1;
    }
    if (visi_[(x - 1) + (y - 1) * 40] == v) {
        return 1;
    }

    return 0;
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

void Visibility::map_see(int _fx, int _fy, int maxdist)
{
    int xc, yc, x, y, dist;

    bzero(visi_, sizeof(char) * SIZE * SIZE);

    ox_ = _fx;
    oy_ = _fy;
    xc = _fx;
    yc = _fy;

    add_vis(_fx, _fy, 1);

    for (dist = 1; dist < maxdist + 1; dist++) {
        for (x = xc - dist; x <= xc + dist; x++) {
            if (close_vis_see(x, yc - dist, dist)) {
                add_vis(x, yc - dist, dist + 1);
            }
            if (close_vis_see(x, yc + dist, dist)) {
                add_vis(x, yc + dist, dist + 1);
            }
        }
        for (y = yc - dist + 1; y <= yc + dist - 1; y++) {
            if (close_vis_see(xc - dist, y, dist)) {
                add_vis(xc - dist, y, dist + 1);
            }
            if (close_vis_see(xc + dist, y, dist)) {
                add_vis(xc + dist, y, dist + 1);
            }
        }
    }
}

void Visibility::map_go(int _fx, int _fy, int maxdist)
{
    int xc, yc, x, y, dist;

    bzero(visi_, sizeof(char) * SIZE * SIZE);

    ox_ = _fx;
    oy_ = _fy;
    xc = _fx;
    yc = _fy;

    add_vis(_fx, _fy, 1);

    for (dist = 1; dist < maxdist + 1; dist++) {
        for (x = xc - dist; x <= xc + dist; x++) {
            if (close_vis_go(x, yc - dist, dist)) {
                add_vis(x, yc - dist, dist + 1);
            }
            if (close_vis_go(x, yc + dist, dist)) {
                add_vis(x, yc + dist, dist + 1);
            }
        }
        for (y = yc - dist + 1; y <= yc + dist - 1; y++) {
            if (close_vis_go(xc - dist, y, dist)) {
                add_vis(xc - dist, y, dist + 1);
            }
            if (close_vis_go(xc + dist, y, dist)) {
                add_vis(xc + dist, y, dist + 1);
            }
        }
    }
}

void Visibility::reset_go(int xc, int yc)
{
    int x, y, cn;

    for (y = max(0, yc - 18); y < min(MAPY - 1, yc + 18); y++) {
        for (x = max(0, xc - 18); x < min(MAPX - 1, xc + 18); x++) {
            if ((cn = world.map[x + y * MAPX].ch) != 0) {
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
        if ((c->kindred & KIN_MONSTER) && !(c->flags & (CF_USURP | CF_THRALL))) {
            ismonster_ = 1;
        } else {
            ismonster_ = 0;
        }
        map_see(_fx, _fy, maxdist);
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
        ismonster_ = 0;
        map_see(_fx, _fy, maxdist);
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
        map_go(_fx, _fy, 15);
    }
    tmp = check_vis(tx, ty);

    game().profiler.stop(17, prof);

    return tmp;
}
