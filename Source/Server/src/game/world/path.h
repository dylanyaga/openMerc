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
 * The pathfinder: an A* search from a character to a target tile (or next
 * to one or two), giving the direction of the first step. Targets no path
 * was found to are remembered for the rest of the tick ("bad targets").
 *
 * One Pathfinder belongs to the Game (game().pathfinder) and keeps its node
 * pool between searches.
 */
#ifndef OPENMERC_PATH_H
#define OPENMERC_PATH_H

#include <vector>

#include "core/world.h"

class Character; /* core/entity.h */

class Pathfinder {
  public:
    /* the node pool, the node map and the bad-target map, all empty */
    void init(void);

    /* the direction (DX_) of the first step of <c> towards the target,
	   or -1 (no path, or a bad target: then remembered as one). mode 0:
	   onto (x1,y1); 1: next to it; 2: next to (x1,y1) or (x2,y2); 3: next
	   to (x1,y1), with the cost guessed as for 2 (Character::go_to's flag) */
    int find(Character c, int x1, int y1, int mode, int x2, int y2);

    bool is_bad_target(int x, int y) const;
    void add_bad_target(int x, int y);

  private:
    /* a search takes at most this many nodes: the legacy cap for everyone
       (NPCs keep their old budget) ... */
    static constexpr int LEGACY_MAXNODE = 4096;
    /* ... and a played character's click, which now reaches across the
       whole 64x64 window, gets the pool's full size */
    static constexpr int MAXNODE = 16384;

    struct Node {
        int x, y, dir;   // coordinates of current node and dir we originally came from
        int tcost, cost; // total (guessed) cost, cost of steps so far
        int visited;
        int cdir; // current direction

        Node *prev, *next;
    };

    Records<Node *> nmap_;      /* per tile: its node in this search */
    Records<Node> nodes_;       /* the pool */
    Records<unsigned int> bad_; /* per tile: bad target until this tick */
    /* the open nodes, by tcost: those of one cost are a list, the newest first */
    std::vector<Node *> open_;
    size_t cheapest_ = 0; /* no open node costs less */
    int maxnode_ = 0;     /* nodes used in this search */

    /* this search */
    int step_ = 0;
    unsigned int mapblock_ = 0;
    int tx1_ = 0, ty1_ = 0, tx2_ = 0, ty2_ = 0, mode_ = 0, maxstep_ = 0;
    int failed_ = 0;

    static int xcost(int fx, int fy, int tx, int ty);
    int cost(int fx, int fy, int cdir) const;
    void open(Node *node);
    void close(Node *node);
    int add_node(int x, int y, int dir, int ccost, int cdir);
    bool check_target(int m) const;
    void add_successors(Node *node);
    int astar(int fx, int fy, int cdir);
};

#endif
