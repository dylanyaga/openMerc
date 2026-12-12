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
 * Tile: a handle on a map tile (game_world().map, struct map in data.h), the
 * index m = x + y * MAPX (XY2M). Unlike the other handles, 0 is a real
 * tile (0,0); sane() checks the index, at(x, y) builds one from
 * coordinates (check SANEXY first where they may be off the map).
 * See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_TILE_H
#define OPENMERC_ENTITY_TILE_H

#include "core/data.h"
#include "core/entity/character.h"
#include "core/entity/item.h"

class Tile {
  public:
    constexpr Tile() = default;
    constexpr explicit Tile(int m) : m_(m)
    {}
    static constexpr Tile at(int x, int y)
    {
#ifdef MERC_CHECKED
        if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
            records_out_of_range((size_t)(unsigned)x + (size_t)(unsigned)y * MAPX, (size_t)MAPX * MAPY,
                                 sizeof(struct map));
        }
#endif
        return Tile(x + y * MAPX);
    }

    constexpr int nr() const
    {
        return m_;
    }
    constexpr int x() const
    {
        return m_ % MAPX;
    }
    constexpr int y() const
    {
        return m_ / MAPX;
    }
    constexpr bool sane() const
    {
        return m_ >= 0 && m_ < MAPX * MAPY;
    }

    struct map &rec() const
    {
        return game_world().map[m_];
    }
    struct map *operator->() const
    {
        return &game_world().map[m_];
    }

    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    } /* MF_ */
    Character character() const
    {
        return Character((int)rec().ch);
    }
    Character to_character() const
    {
        return Character((int)rec().to_ch);
    } /* the one moving onto it */
    Item item() const
    {
        return Item((int)rec().it);
    }

    /* the daylight reaching the tile: all of it outdoors, indoors the
	   tile's share of it (dlight, 0..256; game/world/map.h) */
    int daylight() const
    {
        if (!has(MF_INDOORS)) {
            return globals()->dlight;
        }
        return (globals()->dlight * rec().dlight) / 256;
    }

    /* whether a character may step onto it: no one there or arriving, no
       wall, no blocking item (game/characters/act.cpp, was plr_check_target) */
    bool can_enter() const;

    constexpr bool operator==(const Tile &o) const
    {
        return m_ == o.m_;
    }

  private:
    int m_ = 0;
};

#endif
