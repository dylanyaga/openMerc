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

#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <new>

#include "core/server.h"
#include "core/entity.h"
#include "app/app.h"
#include "app/game.h"
#include "net/connection.h"

void Visibility::init(void)
{
    if (!views_.allocate(MAXCHARS)) { /* zeroed memory: only the characters who look take room */
        throw std::bad_alloc();
    }
    memset(shared_, 0, sizeof(shared_));
    visi_ = nullptr;
    ox_ = oy_ = 0;
    hits_ = misses_ = 0;
    scale_ = std::clamp(app().config.get_int("sight_scale", 1), 1, MAX_SCALE);
    map_size_ = scale_ == 1 ? 40 : SIZE;
    stride_ = map_size_;
}

const Visibility::View &Visibility::view(Character c) const
{
    return views_[c.nr()];
}

/* switch to the shared map; its spot is forgotten when a character's map
   was in use, or it held something else (WALKING, or sight that far) */
inline void Visibility::use_shared(int what)
{
    if (visi_ != shared_ || shared_for_ != what) {
        visi_ = shared_;
        shared_for_ = what;
        ox_ = oy_ = 0;
    }
}

inline void Visibility::add_vis(int x, int y, int v)
{
    const int half = stride_ / 2;

    if (!visi_[(x - ox_ + half) + (y - oy_ + half) * stride_]) {
        visi_[(x - ox_ + half) + (y - oy_ + half) * stride_] = v;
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
    const int stride = vis.stride_;
    x = x - vis.ox_ + stride / 2;
    y = y - vis.oy_ + stride / 2;

    if (visi[(x + 1) + (y)*stride] == ring) {
        return true;
    }
    if (visi[(x - 1) + (y)*stride] == ring) {
        return true;
    }
    if (visi[(x) + (y + 1) * stride] == ring) {
        return true;
    }
    if (visi[(x) + (y - 1) * stride] == ring) {
        return true;
    }
    if (visi[(x + 1) + (y + 1) * stride] == ring) {
        return true;
    }
    if (visi[(x + 1) + (y - 1) * stride] == ring) {
        return true;
    }
    if (visi[(x - 1) + (y + 1) * stride] == ring) {
        return true;
    }
    if (visi[(x - 1) + (y - 1) * stride] == ring) {
        return true;
    }

    return false;
}

inline int Visibility::check_vis(int x, int y) const
{
    int best = 99;

    x = x - ox_ + stride_ / 2;
    y = y - oy_ + stride_ / 2;

    if (visi_[(x + 1) + (y + 0) * stride_] && visi_[(x + 1) + (y + 0) * stride_] < best) {
        best = visi_[(x + 1) + (y + 0) * stride_];
    }
    if (visi_[(x - 1) + (y + 0) * stride_] && visi_[(x - 1) + (y + 0) * stride_] < best) {
        best = visi_[(x - 1) + (y + 0) * stride_];
    }
    if (visi_[(x + 0) + (y + 1) * stride_] && visi_[(x + 0) + (y + 1) * stride_] < best) {
        best = visi_[(x + 0) + (y + 1) * stride_];
    }
    if (visi_[(x + 0) + (y - 1) * stride_] && visi_[(x + 0) + (y - 1) * stride_] < best) {
        best = visi_[(x + 0) + (y - 1) * stride_];
    }
    if (visi_[(x + 1) + (y + 1) * stride_] && visi_[(x + 1) + (y + 1) * stride_] < best) {
        best = visi_[(x + 1) + (y + 1) * stride_];
    }
    if (visi_[(x + 1) + (y - 1) * stride_] && visi_[(x + 1) + (y - 1) * stride_] < best) {
        best = visi_[(x + 1) + (y - 1) * stride_];
    }
    if (visi_[(x - 1) + (y + 1) * stride_] && visi_[(x - 1) + (y + 1) * stride_] < best) {
        best = visi_[(x - 1) + (y + 1) * stride_];
    }
    if (visi_[(x - 1) + (y - 1) * stride_] && visi_[(x - 1) + (y - 1) * stride_] < best) {
        best = visi_[(x - 1) + (y - 1) * stride_];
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

    bzero(v.visi_, sizeof(char) * v.stride_ * v.stride_);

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

bool Visibility::Wide::sees(int tx, int ty) const
{
    const int sx = tx - x + WIDE_SIZE / 2, sy = ty - y + WIDE_SIZE / 2;

    if (sx < 1 || sy < 1 || sx > WIDE_SIZE - 2 || sy > WIDE_SIZE - 2) {
        return false;
    }
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            if (vis[(sx + ox) + (sy + oy) * WIDE_SIZE]) {
                return true;
            }
        }
    }
    return false;
}

void Visibility::fill_wide(Wide &w, int x, int y)
{
    char *keep_visi = visi_;
    const int keep_ox = ox_, keep_oy = oy_, keep_stride = stride_;

    visi_ = w.vis;
    stride_ = WIDE_SIZE;
    Sight(false).fill(*this, x, y, WIDE_RINGS);
    w.x = x;
    w.y = y;
    visi_ = keep_visi; /* the map in use stays as it was */
    ox_ = keep_ox;
    oy_ = keep_oy;
    stride_ = keep_stride;
}

void Visibility::reset_go(int xc, int yc)
{
    int x, y, cn;

    for (y = max(0, yc - 18 * scale_); y < min(MAPY - 1, yc + 18 * scale_); y++) {
        for (x = max(0, xc - 18 * scale_); x < min(MAPX - 1, xc + 18 * scale_); x++) {
            if ((cn = Tile::at(x, y)->ch) != 0) {
                views_[cn].x = views_[cn].y = 0;
            }
        }
    }

    for (int nr = 1; nr < MAXPLAYER; nr++) {
        Wide &wide = game().net.connection(nr).wide;

        if (abs(wide.x - xc) <= WIDE_RINGS + 1 && abs(wide.y - yc) <= WIDE_RINGS + 1) {
            wide.x = wide.y = 0;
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

    use_shared(maxdist);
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

    use_shared(WALKING);
    if (ox_ != _fx || oy_ != _fy) {
        Walk().fill(*this, _fx, _fy, 15);
    }
    tmp = check_vis(tx, ty);

    game().profiler.stop(17, prof);

    return tmp;
}
