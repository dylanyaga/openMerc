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
 *    one more map, keyed only by its spot: asking one right after the other
 *    from the same spot reuses the other kind's map.
 * reset_go() forgets the maps of everyone near a tile that changed (a door,
 * a wall), and the shared map.
 */
#ifndef OPENMERC_VISIBILITY_H
#define OPENMERC_VISIBILITY_H

#include <vector>

class Character; /* core/entity.h */

class Visibility {
  public:
    static constexpr int SIZE = 40; /* a map is SIZE x SIZE, its spot at (20,20) */

    /* a character's sight map: the spot it was computed for, and the map */
    struct View {
        int x, y;
        char vis[SIZE * SIZE];
    };

    /* a View for every character number, all empty; nothing cached */
    void init(void);

    /* what <c> sees of (tx,ty) from (fx,fy), up to maxdist tiles: the
	   distance, 0 = not seen (c's own map) */
    int can_see(Character c, int fx, int fy, int tx, int ty, int maxdist);
    /* the same for no one in particular (the shared map; never a monster) */
    int can_see_from(int fx, int fy, int tx, int ty, int maxdist);
    /* whether (tx,ty) can be reached on foot from (fx,fy), within 15 tiles:
	   the distance, 0 = no (the shared map) */
    int can_go(int fx, int fy, int tx, int ty);
    /* something at (x,y) changed: forget the maps of the characters within
	   18 tiles, and the shared map */
    void reset_go(int x, int y);

    /* a wide sight map for what a player's view shows: the same rings as a character's map, out to WIDE_RINGS, around
       the spot x, y it was filled for. Only players have one (it costs 5 KB), it is not used for gameplay sight. */
    static constexpr int WIDE_SIZE = 72; /* WIDE_RINGS + 1 each way, and a tile's neighbours, around the spot */
    static constexpr int WIDE_RINGS = 33;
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
    std::vector<View> views_; /* per character number */
    char shared_[SIZE * SIZE] = {};

    /* the map being worked on (a character's or the shared one), and its spot */
    char *visi_ = nullptr;
    int ox_ = 0, oy_ = 0;
    int stride_ = SIZE; /* the map being worked on is stride_ x stride_ with its spot in the middle */

    int hits_ = 0, misses_ = 0;

    void use_shared(void);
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
