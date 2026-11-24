/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "core/server.h"
#include "game/npc/driver.h"

#define fx _fx

struct node {
    int x, y, dir;   // coordinates of current node and dir we originally came from
    int tcost, cost; // total (guessed) cost, cost of steps so far
    int visited;
    int cdir; // current direction

    struct node *prev, *next;
};

struct node **nmap = NULL;
struct node *ngo = NULL;

struct node *nodes = NULL;
static int maxnode = 0;

#define MAXNODE 4096

struct badtarget {
    unsigned int tick;
};

struct badtarget *bad;

static int ccn, step;
static unsigned int mapblock;
static int tx1, ty1, tx2, ty2, mode, maxstep;
static int failed = 0;

static int xcost(int fx, int fy, int tx, int ty)
{
    int dx, dy;

    dx = abs(fx - tx);
    dy = abs(fy - ty);

    if (dx > dy) {
        return (dx << 1) + dy;
    } else {
        return (dy << 1) + dx;
    }
}

static int cost(int fx, int fy, int cdir)
{
    if (mode == 0 || mode == 1) {
        return xcost(fx, fy, tx1, ty1);
    } else {
        int ndir, dirdiff1, dirdiff2;

        ndir = drv_dcoor2dir(tx1 - fx, ty1 - fy);
        dirdiff1 = drv_turncount(cdir, ndir);

        ndir = drv_dcoor2dir(tx2 - fx, ty2 - fy);
        dirdiff2 = drv_turncount(cdir, ndir);

        return min(xcost(fx, fy, tx1, ty1) + 12 + dirdiff1, xcost(fx, fy, tx2, ty2) + dirdiff2);
    }
}

int init_node(void)
{
    nmap = (struct node **)calloc(MAPX * MAPY, sizeof(struct node *));
    if (!nmap) {
        return 0;
    }

    // calloc, not malloc: astar() reuses nodes[0] as the start node without
    // initialising next/prev/visited. The legacy build relied on fresh heap
    // memory being zero for the first search (later searches see stale links
    // from the previous one - legacy pathfinder behaviour, kept as is for now).
    //
    // TODO (known bug, kept on purpose until gameplay may differ from the
    // original): after astar() takes the start node off the go list, the
    // list's head is the start node's stale next link, so leftover nodes of
    // the previous search (maybe another character's) are expanded like real
    // ones; one that lies on or next to the new target ends the search with
    // its old first-step direction, an odd step now and then. Fix: set the
    // start node's next, prev and visited in astar(). Changes the golden
    // reference (every NPC walks), so re-record it with the fix.
    nodes = (struct node *)calloc(MAXNODE, sizeof(struct node));
    if (!nodes) {
        return 0;
    }

    bad = (struct badtarget *)calloc(MAPX * MAPY, sizeof(struct badtarget));

    return 1;
}

int add_node(int x, int y, int dir, int ccost, int cdir)
{
    int m, tcost, gcost;
    struct node *node, *tmp, *prev, *next;

    if (x < 1 || x >= MAPX || y < 1 || y >= MAPY) {
        return 0;
    }

    m = x + y * MAPX;
    gcost = cost(x, y, cdir);
    tcost = ccost + gcost;

    if ((tmp = nmap[m]) != NULL) {
        if (tmp->tcost <= tcost) {
            return 0; // other node is better or equal, no need to try this one
        }
        if (!tmp->visited) {
            prev = tmp->prev;
            next = tmp->next;

            if (prev) {
                prev->next = next;
            } else {
                ngo = next;
            }

            if (next) {
                next->prev = prev;
            }
        }
        node = tmp;
    } else {
        if (maxnode >= maxstep) {
            failed = 1;
            return 0;
        }
        node = &nodes[maxnode++];
        node->x = x;
        node->y = y;
    }

    node->cost = ccost;
    node->tcost = tcost;
    node->dir = dir;
    node->visited = 0;
    node->cdir = cdir;

    nmap[m] = node;

    // find correct position in sorted list
    for (tmp = ngo, prev = NULL; tmp; tmp = tmp->next) {
        if (tmp->tcost >= node->tcost) {
            break;
        }
        prev = tmp;
    }

    // previous node -> next
    if (prev) {
        prev->next = node;
    } else {
        ngo = node;
    }

    // current node -> prev
    node->prev = prev;

    // next node -> prev
    if (tmp) {
        tmp->prev = node;
    }

    // current node -> next
    node->next = tmp;

    return 1;
}

static inline int dr_check_target(int m)
{
    int in;

    if (((unsigned int)world.map[m].flags & mapblock) || world.map[m].ch || world.map[m].to_ch ||
        ((in = world.map[m].it) && (world.items[in].flags & IF_MOVEBLOCK) && world.items[in].driver != IDR_DOOR)) {
        return 0;
    }

    return 1;
}

/*static int rem_node(struct node *node)
   {
        struct node *prev,*next;

        prev=node->prev;
        next=node->next;

        if (prev) prev->next=next;
        else ngo=next;
        if (next) next->prev=prev;

        return 1;
   }*/

static void add_suc(struct node *node)
{
    if (!node->dir) {
        if (dr_check_target(node->x + node->y * MAPX + 1)) {
            add_node(node->x + 1, node->y, DX_RIGHT, node->cost + 2 + drv_turncount(node->cdir, DX_RIGHT), DX_RIGHT);
        }
        if (dr_check_target(node->x + node->y * MAPX - 1)) {
            add_node(node->x - 1, node->y, DX_LEFT, node->cost + 2 + drv_turncount(node->cdir, DX_LEFT), DX_LEFT);
        }
        if (dr_check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x, node->y + 1, DX_DOWN, node->cost + 2 + drv_turncount(node->cdir, DX_DOWN), DX_DOWN);
        }
        if (dr_check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x, node->y - 1, DX_UP, node->cost + 2 + drv_turncount(node->cdir, DX_UP), DX_UP);
        }

        if (dr_check_target(node->x + node->y * MAPX + 1 + MAPX) && dr_check_target(node->x + node->y * MAPX + 1) &&
            dr_check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x + 1, node->y + 1, DX_RIGHTDOWN, node->cost + 3 + drv_turncount(node->cdir, DX_RIGHTDOWN),
                     DX_RIGHTDOWN);
        }

        if (dr_check_target(node->x + node->y * MAPX + 1 - MAPX) && dr_check_target(node->x + node->y * MAPX + 1) &&
            dr_check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x + 1, node->y - 1, DX_RIGHTUP, node->cost + 3 + drv_turncount(node->cdir, DX_RIGHTUP),
                     DX_RIGHTUP);
        }

        if (dr_check_target(node->x + node->y * MAPX - 1 + MAPX) && dr_check_target(node->x + node->y * MAPX - 1) &&
            dr_check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x - 1, node->y + 1, DX_LEFTDOWN, node->cost + 3 + drv_turncount(node->cdir, DX_LEFTDOWN),
                     DX_LEFTDOWN);
        }

        if (dr_check_target(node->x + node->y * MAPX - 1 - MAPX) && dr_check_target(node->x + node->y * MAPX - 1) &&
            dr_check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x - 1, node->y - 1, DX_LEFTUP, node->cost + 3 + drv_turncount(node->cdir, DX_LEFTUP),
                     DX_LEFTUP);
        }
    } else {
        if (dr_check_target(node->x + node->y * MAPX + 1)) {
            add_node(node->x + 1, node->y, node->dir, node->cost + 2 + drv_turncount(node->cdir, DX_RIGHT), DX_RIGHT);
        }
        if (dr_check_target(node->x + node->y * MAPX - 1)) {
            add_node(node->x - 1, node->y, node->dir, node->cost + 2 + drv_turncount(node->cdir, DX_LEFT), DX_LEFT);
        }
        if (dr_check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x, node->y + 1, node->dir, node->cost + 2 + drv_turncount(node->cdir, DX_DOWN), DX_DOWN);
        }
        if (dr_check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x, node->y - 1, node->dir, node->cost + 2 + drv_turncount(node->cdir, DX_UP), DX_UP);
        }

        if (dr_check_target(node->x + node->y * MAPX + 1 + MAPX) && dr_check_target(node->x + node->y * MAPX + 1) &&
            dr_check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x + 1, node->y + 1, node->dir, node->cost + 3 + drv_turncount(node->cdir, DX_RIGHTDOWN),
                     DX_RIGHTDOWN);
        }

        if (dr_check_target(node->x + node->y * MAPX + 1 - MAPX) && dr_check_target(node->x + node->y * MAPX + 1) &&
            dr_check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x + 1, node->y - 1, node->dir, node->cost + 3 + drv_turncount(node->cdir, DX_RIGHTUP),
                     DX_RIGHTUP);
        }

        if (dr_check_target(node->x + node->y * MAPX - 1 + MAPX) && dr_check_target(node->x + node->y * MAPX - 1) &&
            dr_check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x - 1, node->y + 1, node->dir, node->cost + 3 + drv_turncount(node->cdir, DX_LEFTDOWN),
                     DX_LEFTDOWN);
        }

        if (dr_check_target(node->x + node->y * MAPX - 1 - MAPX) && dr_check_target(node->x + node->y * MAPX - 1) &&
            dr_check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x - 1, node->y - 1, node->dir, node->cost + 3 + drv_turncount(node->cdir, DX_LEFTUP),
                     DX_LEFTUP);
        }
    }
}

int astar(int fx, int fy, int cdir)
{
    struct node *node;

    node = &nodes[maxnode++];
    node->x = fx;
    node->y = fy;
    node->dir = 0;
    node->cost = 0;
    node->tcost = node->cost + cost(fx, fy, cdir);
    node->cdir = cdir;

    ngo = node;
    nmap[fx + fy * MAPX] = node;

    while (ngo && !failed) {
        // get first node in go list
        node = ngo;

        // remove node from go list
        ngo = ngo->next;
        if (ngo) {
            ngo->prev = NULL;
        }

        node->visited = 1;
        step++;

        if (mode == 0 && node->x == tx1 && node->y == ty1) {
            return node->dir;
        }
        if (mode != 0 && abs(node->x - tx1) + abs(node->y - ty1) == 1) {
            return node->dir;
        }
        if (mode == 2 && abs(node->x - tx2) + abs(node->y - ty2) == 1) {
            return node->dir;
        }
        add_suc(node);
    }

    return -1;
}

int is_bad_target(int x, int y)
{
    return bad[x + y * MAPX].tick > (unsigned int)world.globals->ticker;
}

void add_bad_target(int x, int y)
{
    bad[x + y * MAPX].tick = world.globals->ticker + 1;
}

int pathfinder(int cn, int x1, int y1, int flag, int x2, int y2)
{
    int tmp, n;

    if (world.chars[cn].x < 1 || world.chars[cn].x >= MAPX) {
        return -1;
    }
    if (world.chars[cn].y < 1 || world.chars[cn].y >= MAPY) {
        return -1;
    }
    if (x1 < 1 || x1 >= MAPX) {
        return -1;
    }
    if (y1 < 1 || y1 >= MAPY) {
        return -1;
    }
    if (x2 < 0 || x2 >= MAPX) {
        return -1;
    }
    if (y2 < 0 || y2 >= MAPY) {
        return -1;
    }

    if (is_bad_target(x1, y1)) {
        return -1;
    }

    ccn = cn;
    if ((world.chars[cn].kindred & KIN_MONSTER) && !(world.chars[cn].flags & (CF_USURP | CF_THRALL))) {
        mapblock = MF_NOMONST | MF_MOVEBLOCK;
    } else {
        mapblock = MF_MOVEBLOCK;
    }
    if (!(world.chars[cn].flags & (CF_PLAYER | CF_USURP))) {
        mapblock |= MF_DEATHTRAP;
    }

    step = 0;
    tx1 = x1;
    tx2 = x2;
    ty1 = y1;
    ty2 = y2;
    mode = flag;

    if (flag == 0 && !dr_check_target(tx1 + ty1 * MAPX)) {
        return -1;
    }

    if (world.chars[cn].attack_cn ||
        (!(world.chars[cn].flags & (CF_PLAYER | CF_USURP)) && world.chars[cn].data[NPD_INVISATTACK])) {
        maxstep = max(abs(world.chars[cn].x - x1), abs(world.chars[cn].y - y1)) * 4 + 50;
    } else {
        maxstep = max(abs(world.chars[cn].x - x1), abs(world.chars[cn].y - y1)) * 8 + 100;
    }

    if (world.chars[cn].temp == CT_GROLMY) {
        maxstep += 4000; // hack for grolmy (stunrun.c)
    }
    if (maxstep > MAXNODE) {
        maxstep = MAXNODE;
    }

    tmp = astar(world.chars[cn].x, world.chars[cn].y, world.chars[cn].dir);

    //if (cn==20) do_sayx(cn,"astar=%d, steps=%d, nodes=%d (%d)",tmp,step,maxnode,maxstep);

    //if (step>100) do_sayx(20,"%s (%d) astar=%d, steps=%d, nodes=%d (%d)",world.chars[cn].name,cn,tmp,step,maxnode,maxstep);

    for (n = 0; n < maxnode; n++) {
        nmap[nodes[n].x + nodes[n].y * MAPX] = NULL;
    }

    ngo = NULL;
    maxnode = 0;
    failed = 0;

    if (tmp == -1) {
        add_bad_target(x1, y1);
    }

    return tmp;
}
