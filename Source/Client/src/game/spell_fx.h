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
 * The spell visuals running in the world (Common/spell_visuals.h): the server puts a kind on a tile for a few
 * ticks, the client starts a picture on the character standing there and times it itself, so it lasts its
 * own two seconds. Kept per character number; a new cast restarts the picture.
 */
#ifndef OPENMERC_SPELL_FX_H
#define OPENMERC_SPELL_FX_H

#include <vector>

struct SpellFx {
    /* how long a picture lasts, in ticks (2 s) */
    static constexpr int LIFETIME = 36;

    struct Entry {
        int ch = 0, kind = 0, start = 0;
        int x = 0, y = 0; /* ch 0: the map tile the picture stays on */
    };
    std::vector<Entry> list;

    /* the picture of kind on character ch starts at tick now (again, if one runs) */
    void start(int ch, int kind, int now)
    {
        for (Entry &e : list) {
            if (e.ch == ch) {
                e.kind = kind;
                e.start = now;
                return;
            }
        }
        list.push_back({ch, kind, now});
    }
    /* the picture of kind on map tile x,y starts at tick now, whoever stands there or nobody */
    void start_at(int x, int y, int kind, int now)
    {
        for (Entry &e : list) {
            if (!e.ch && e.x == x && e.y == y) {
                e.kind = kind;
                e.start = now;
                return;
            }
        }
        list.push_back({0, kind, now, x, y});
    }
    /* the picture staying on map tile x,y, nullptr: none */
    const Entry *at(int x, int y) const
    {
        for (const Entry &e : list) {
            if (!e.ch && e.x == x && e.y == y) {
                return &e;
            }
        }
        return nullptr;
    }
    /* an entry's age in sixteenths of a tick */
    static int age_of(const Entry &e, int now, float frac)
    {
        const int a = (int)(((float)(now - e.start) + frac) * 16.0f);
        return a < 0 ? 0 : a;
    }
    /* the kind running on ch, -1: none */
    int kind_of(int ch) const
    {
        for (const Entry &e : list) {
            if (e.ch == ch) {
                return e.kind;
            }
        }
        return -1;
    }
    /* its age in sixteenths of a tick (frac: how far into the tick the picture is), 0 if none */
    int age16(int ch, int now, float frac) const
    {
        for (const Entry &e : list) {
            if (e.ch == ch) {
                return age_of(e, now, frac);
            }
        }
        return 0;
    }
    /* drop what has run out */
    void expire(int now)
    {
        for (size_t i = 0; i < list.size();) {
            if (now - list[i].start >= LIFETIME) {
                list.erase(list.begin() + (long)i);
            } else {
                i++;
            }
        }
    }
};

#endif
