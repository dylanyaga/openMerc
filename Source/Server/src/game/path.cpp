/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "game/path.h"
#include "core/server.h"
#include "game/npc/driver.h"

int Pathfinder::xcost(int fx, int fy, int tx, int ty)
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

int Pathfinder::cost(int fx, int fy, int cdir) const
{
    if (mode_ == 0 || mode_ == 1) {
        return xcost(fx, fy, tx1_, ty1_);
    } else {
        int ndir, dirdiff1, dirdiff2;

        ndir = drv_dcoor2dir(tx1_ - fx, ty1_ - fy);
        dirdiff1 = drv_turncount(cdir, ndir);

        ndir = drv_dcoor2dir(tx2_ - fx, ty2_ - fy);
        dirdiff2 = drv_turncount(cdir, ndir);

        return min(xcost(fx, fy, tx1_, ty1_) + 12 + dirdiff1, xcost(fx, fy, tx2_, ty2_) + dirdiff2);
    }
}

void Pathfinder::init(void)
{
    nmap_.assign(MAPX * MAPY, nullptr);

    // zeroed, as the original's calloc: astar() reuses nodes[0] as the start
    // node without initialising next/prev/visited. The legacy build relied on
    // fresh heap memory being zero for the first search (later searches see
    // stale links from the previous one - legacy pathfinder behaviour, kept
    // as is for now).
    //
    // TODO (known bug, kept on purpose until gameplay may differ from the
    // original): after astar() takes the start node off the go list, the
    // list's head is the start node's stale next link, so leftover nodes of
    // the previous search (maybe another character's) are expanded like real
    // ones; one that lies on or next to the new target ends the search with
    // its old first-step direction, an odd step now and then. Fix: set the
    // start node's next, prev and visited in astar(). Changes the golden
    // reference (every NPC walks), so re-record it with the fix.
    nodes_.assign(MAXNODE, Node{});

    bad_.assign(MAPX * MAPY, 0);

    ngo_ = nullptr;
    maxnode_ = 0;
    failed_ = 0;
}

int Pathfinder::add_node(int x, int y, int dir, int ccost, int cdir)
{
    int m, tcost, gcost;
    Node *node, *tmp, *prev, *next;

    if (x < 1 || x >= MAPX || y < 1 || y >= MAPY) {
        return 0;
    }

    m = x + y * MAPX;
    gcost = cost(x, y, cdir);
    tcost = ccost + gcost;

    if ((tmp = nmap_[m]) != NULL) {
        if (tmp->tcost <= tcost) {
            return 0; // other node is better or equal, no need to try this one
        }
        if (!tmp->visited) {
            prev = tmp->prev;
            next = tmp->next;

            if (prev) {
                prev->next = next;
            } else {
                ngo_ = next;
            }

            if (next) {
                next->prev = prev;
            }
        }
        node = tmp;
    } else {
        if (maxnode_ >= maxstep_) {
            failed_ = 1;
            return 0;
        }
        node = &nodes_[maxnode_++];
        node->x = x;
        node->y = y;
    }

    node->cost = ccost;
    node->tcost = tcost;
    node->dir = dir;
    node->visited = 0;
    node->cdir = cdir;

    nmap_[m] = node;

    // find correct position in sorted list
    for (tmp = ngo_, prev = NULL; tmp; tmp = tmp->next) {
        if (tmp->tcost >= node->tcost) {
            break;
        }
        prev = tmp;
    }

    // previous node -> next
    if (prev) {
        prev->next = node;
    } else {
        ngo_ = node;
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

bool Pathfinder::check_target(int m) const
{
    int in;

    if (((unsigned int)world.map[m].flags & mapblock_) || world.map[m].ch || world.map[m].to_ch ||
        ((in = world.map[m].it) && (world.items[in].flags & IF_MOVEBLOCK) && world.items[in].driver != IDR_DOOR)) {
        return false;
    }

    return true;
}

void Pathfinder::add_successors(Node *node)
{
    if (!node->dir) {
        if (check_target(node->x + node->y * MAPX + 1)) {
            add_node(node->x + 1, node->y, DX_RIGHT, node->cost + 2 + drv_turncount(node->cdir, DX_RIGHT), DX_RIGHT);
        }
        if (check_target(node->x + node->y * MAPX - 1)) {
            add_node(node->x - 1, node->y, DX_LEFT, node->cost + 2 + drv_turncount(node->cdir, DX_LEFT), DX_LEFT);
        }
        if (check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x, node->y + 1, DX_DOWN, node->cost + 2 + drv_turncount(node->cdir, DX_DOWN), DX_DOWN);
        }
        if (check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x, node->y - 1, DX_UP, node->cost + 2 + drv_turncount(node->cdir, DX_UP), DX_UP);
        }

        if (check_target(node->x + node->y * MAPX + 1 + MAPX) && check_target(node->x + node->y * MAPX + 1) &&
            check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x + 1, node->y + 1, DX_RIGHTDOWN, node->cost + 3 + drv_turncount(node->cdir, DX_RIGHTDOWN),
                     DX_RIGHTDOWN);
        }

        if (check_target(node->x + node->y * MAPX + 1 - MAPX) && check_target(node->x + node->y * MAPX + 1) &&
            check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x + 1, node->y - 1, DX_RIGHTUP, node->cost + 3 + drv_turncount(node->cdir, DX_RIGHTUP),
                     DX_RIGHTUP);
        }

        if (check_target(node->x + node->y * MAPX - 1 + MAPX) && check_target(node->x + node->y * MAPX - 1) &&
            check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x - 1, node->y + 1, DX_LEFTDOWN, node->cost + 3 + drv_turncount(node->cdir, DX_LEFTDOWN),
                     DX_LEFTDOWN);
        }

        if (check_target(node->x + node->y * MAPX - 1 - MAPX) && check_target(node->x + node->y * MAPX - 1) &&
            check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x - 1, node->y - 1, DX_LEFTUP, node->cost + 3 + drv_turncount(node->cdir, DX_LEFTUP),
                     DX_LEFTUP);
        }
    } else {
        if (check_target(node->x + node->y * MAPX + 1)) {
            add_node(node->x + 1, node->y, node->dir, node->cost + 2 + drv_turncount(node->cdir, DX_RIGHT), DX_RIGHT);
        }
        if (check_target(node->x + node->y * MAPX - 1)) {
            add_node(node->x - 1, node->y, node->dir, node->cost + 2 + drv_turncount(node->cdir, DX_LEFT), DX_LEFT);
        }
        if (check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x, node->y + 1, node->dir, node->cost + 2 + drv_turncount(node->cdir, DX_DOWN), DX_DOWN);
        }
        if (check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x, node->y - 1, node->dir, node->cost + 2 + drv_turncount(node->cdir, DX_UP), DX_UP);
        }

        if (check_target(node->x + node->y * MAPX + 1 + MAPX) && check_target(node->x + node->y * MAPX + 1) &&
            check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x + 1, node->y + 1, node->dir, node->cost + 3 + drv_turncount(node->cdir, DX_RIGHTDOWN),
                     DX_RIGHTDOWN);
        }

        if (check_target(node->x + node->y * MAPX + 1 - MAPX) && check_target(node->x + node->y * MAPX + 1) &&
            check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x + 1, node->y - 1, node->dir, node->cost + 3 + drv_turncount(node->cdir, DX_RIGHTUP),
                     DX_RIGHTUP);
        }

        if (check_target(node->x + node->y * MAPX - 1 + MAPX) && check_target(node->x + node->y * MAPX - 1) &&
            check_target(node->x + node->y * MAPX + MAPX)) {
            add_node(node->x - 1, node->y + 1, node->dir, node->cost + 3 + drv_turncount(node->cdir, DX_LEFTDOWN),
                     DX_LEFTDOWN);
        }

        if (check_target(node->x + node->y * MAPX - 1 - MAPX) && check_target(node->x + node->y * MAPX - 1) &&
            check_target(node->x + node->y * MAPX - MAPX)) {
            add_node(node->x - 1, node->y - 1, node->dir, node->cost + 3 + drv_turncount(node->cdir, DX_LEFTUP),
                     DX_LEFTUP);
        }
    }
}

int Pathfinder::astar(int fx, int fy, int cdir)
{
    Node *node;

    node = &nodes_[maxnode_++];
    node->x = fx;
    node->y = fy;
    node->dir = 0;
    node->cost = 0;
    node->tcost = node->cost + cost(fx, fy, cdir);
    node->cdir = cdir;

    ngo_ = node;
    nmap_[fx + fy * MAPX] = node;

    while (ngo_ && !failed_) {
        // get first node in go list
        node = ngo_;

        // remove node from go list
        ngo_ = ngo_->next;
        if (ngo_) {
            ngo_->prev = NULL;
        }

        node->visited = 1;
        step_++;

        if (mode_ == 0 && node->x == tx1_ && node->y == ty1_) {
            return node->dir;
        }
        if (mode_ != 0 && abs(node->x - tx1_) + abs(node->y - ty1_) == 1) {
            return node->dir;
        }
        if (mode_ == 2 && abs(node->x - tx2_) + abs(node->y - ty2_) == 1) {
            return node->dir;
        }
        add_successors(node);
    }

    return -1;
}

bool Pathfinder::is_bad_target(int x, int y) const
{
    return bad_[x + y * MAPX] > (unsigned int)world.globals->ticker;
}

void Pathfinder::add_bad_target(int x, int y)
{
    bad_[x + y * MAPX] = world.globals->ticker + 1;
}

int Pathfinder::find(Character c, int x1, int y1, int flag, int x2, int y2)
{
    int tmp, n;

    if (c->x < 1 || c->x >= MAPX) {
        return -1;
    }
    if (c->y < 1 || c->y >= MAPY) {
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

    if ((c->kindred & KIN_MONSTER) && !(c->flags & (CF_USURP | CF_THRALL))) {
        mapblock_ = MF_NOMONST | MF_MOVEBLOCK;
    } else {
        mapblock_ = MF_MOVEBLOCK;
    }
    if (!(c->flags & (CF_PLAYER | CF_USURP))) {
        mapblock_ |= MF_DEATHTRAP;
    }

    step_ = 0;
    tx1_ = x1;
    tx2_ = x2;
    ty1_ = y1;
    ty2_ = y2;
    mode_ = flag;

    if (flag == 0 && !check_target(tx1_ + ty1_ * MAPX)) {
        return -1;
    }

    if (c->attack_cn || (!(c->flags & (CF_PLAYER | CF_USURP)) && c->data[NPD_INVISATTACK])) {
        maxstep_ = max(abs(c->x - x1), abs(c->y - y1)) * 4 + 50;
    } else {
        maxstep_ = max(abs(c->x - x1), abs(c->y - y1)) * 8 + 100;
    }

    if (c->temp == CT_GROLMY) {
        maxstep_ += 4000; // hack for grolmy (stunrun.c)
    }
    if (maxstep_ > MAXNODE) {
        maxstep_ = MAXNODE;
    }

    tmp = astar(c->x, c->y, c->dir);

    for (n = 0; n < maxnode_; n++) {
        nmap_[nodes_[n].x + nodes_[n].y * MAPX] = NULL;
    }

    ngo_ = NULL;
    maxnode_ = 0;
    failed_ = 0;

    if (tmp == -1) {
        add_bad_target(x1, y1);
    }

    return tmp;
}
