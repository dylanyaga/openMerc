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
 * Sight and movement: which tiles around a spot can be seen (can_see) or
 * reached on foot (can_go), as a 40x40 map of distances around that spot,
 * filled outwards ring by ring. A tile counts as seen or reachable when one
 * of its eight neighbours is in the map; the answer is that neighbour's
 * distance (1 = next to the spot), 0 = no.
 *
 * One Visibility belongs to the Game (game().visibility). Its caches, kept
 * as the original kept them:
 *  - every character has its own sight map (a View), recomputed only when
 *    asked from another spot than last time; the player's screen is drawn
 *    from it (view()). The maximum distance and whether the character
 *    counts as a monster (monsters don't see across MF_NOMONST tiles) are
 *    not part of the key: a second question from the same spot gets the
 *    first map.
 *  - sight from a spot for no one in particular (light) and movement share
 *    one more map, keyed by its spot and by which of the two it is, and how
 *    far (light put down with one map and taken away with the other would
 *    stay wrong for good).
 * reset_go() forgets the maps of everyone near a tile that changed (a door,
 * a wall), and the shared map.
 */
#ifndef OPENMERC_VISIBILITY_H
#define OPENMERC_VISIBILITY_H

#include "core/world.h"

#include "Common/sizes.h"

class Character; /* core/entity.h */

class Visibility {
  public:
    static constexpr int MAX_SCALE = 2;
    /* storage of a map; it is used as stride_ x stride_ around its spot: 40 (the original size, whose edge
       lookups wrap into the next row, kept as it was) with sight_scale 1, 72 with sight_scale 2 */
    static constexpr int SIZE = 36 * MAX_SCALE;

    /* a character's sight map: the spot it was computed for, and the map */
    struct View {
        int x, y;
        char vis[SIZE * SIZE];
    };

    /* a View for every character number, all empty; nothing cached */
    void init(void);

    /* how far gameplay sight reaches, as a multiple of the original 15 tiles (server.conf sight_scale, 1 or 2:
       2 = a 64x64 sight). Distances in Character::sees are divided by it, so stealth, perception and light
       count as they did and only the reach in tiles grows. */
    int scale(void) const
    {
        return scale_;
    }
    int sight_range(void) const
    {
        return 15 * scale_;
    }

    /* what <c> sees of (tx,ty) from (fx,fy), up to maxdist tiles: the
	   distance, 0 = not seen (c's own map) */
    int can_see(Character c, int fx, int fy, int tx, int ty, int maxdist);
    /* the same for no one in particular (the shared map; never a monster) */
    int can_see_from(int fx, int fy, int tx, int ty, int maxdist);
    /* whether (tx,ty) can be reached on foot from (fx,fy), within 15 tiles:
	   the distance, 0 = no (the shared map) */
    int can_go(int fx, int fy, int tx, int ty);
    /* something at (x,y) changed: forget the maps of the characters within
	   18 tiles, the wide maps of the players who may see it, and the shared map */
    void reset_go(int x, int y);
    /* the map changed anywhere: every map is forgotten */
    void forget(void);

    /* a wide sight map for what a player's view shows: the same rings as a character's map, out to WIDE_RINGS, around
       the spot x, y it was filled for. Only players have one (it costs 5 KB), it is not used for gameplay sight. */
    static constexpr int WIDE_RINGS = TILEX / 2 + 1;       /* the grid's half (the window's and its margin) + 1 */
    static constexpr int WIDE_SIZE = 2 * (WIDE_RINGS + 3); /* WIDE_RINGS + 1 each way, and a tile's neighbours */
    struct Wide {
        int x = 0, y = 0;
        char vis[WIDE_SIZE * WIDE_SIZE] = {};

        /* whether the tile (tx,ty) is seen from the spot: any of the map squares around it is reached */
        bool sees(int tx, int ty) const;
    };
    /* fill w for a player at x, y (sight as a player has it) */
    void fill_wide(Wide &w, int x, int y);

    /* c's sight map as last computed */
    const View &view(Character c) const;

    /* how often a character's map was reused / recomputed (logged at the end) */
    int hits(void) const
    {
        return hits_;
    }
    int misses(void) const
    {
        return misses_;
    }

  private:
    Records<View> views_; /* per character number */
    char shared_[SIZE * SIZE] = {};

    /* the map being worked on (a character's or the shared one), and its spot */
    char *visi_ = nullptr;
    int ox_ = 0, oy_ = 0;
    int shared_for_ = 0; /* what the shared map holds: WALKING, or how far sight was asked for */
    static constexpr int WALKING = -1;
    int stride_ = SIZE; /* the map being worked on is stride_ x stride_ with its spot in the middle */

    int hits_ = 0, misses_ = 0;
    int scale_ = 1;
    int map_size_ = 40; /* the stride of a character's and the shared map */

    void use_shared(int what);
    void add_vis(int x, int y, int v);
    int check_vis(int x, int y) const;

    /* how a map spreads from its spot, ring by ring, to every tile next to
       one already reached; what lets it on differs: sight or walking */
    class Reach {
      public:
        /* the map around (fx,fy), up to maxdist rings, into v's current map */
        void fill(Visibility &v, int fx, int fy, int maxdist) const;

      protected:
        ~Reach() = default;
        /* whether the map may spread onto (x,y) */
        virtual bool passes(int x, int y) const = 0;

      private:
        /* (x,y) passes and is next to a tile reached in ring v */
        bool reaches(const Visibility &v, int x, int y, int ring) const;
    };

    /* what can be seen: sight blocks stop it, for monsters also no-monster tiles */
    class Sight final : public Reach {
      public:
        explicit Sight(bool monster) : monster_(monster)
        {}
        bool passes(int x, int y) const override;

      private:
        bool monster_;
    };

    /* where one can walk: move blocks stop it */
    class Walk final : public Reach {
        bool passes(int x, int y) const override;
    };
};

#endif
