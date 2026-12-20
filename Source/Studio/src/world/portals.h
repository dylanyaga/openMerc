/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The portal family as a model without a window: where each transition leads (the three ways the server stores a
   destination), which portals lead back, what kind of link it is, and a free tile to land on. */
#ifndef STUDIO_PORTALS_H
#define STUDIO_PORTALS_H

#include <vector>
#include "world/item_family.h"
#include "world/map_data.h"

/* how an item's destination is kept */
enum class DestKind {
    Absolute, /* x, y in data[0], data[1] (portals, floor traps) or data[1], data[2] (the lab 8 shrine) */
    Relative, /* a ladder or hole: data[0], data[1] = the signed offset from the item, kept as an unsigned 32 bit number */
    Server, /* the server's code decides (the labyrinth entrance, the lab 13 and arena gates) */
    LabExam /* a portal that solves a lab: it takes the player to the lab's exam room, x and y are not used */
};

struct Destination {
    DestKind kind = DestKind::Server;
    int x = 0, y = 0; /* the tile it leads to (Absolute and Relative only) */
    bool editable() const
    {
        return kind == DestKind::Absolute || kind == DestKind::Relative;
    }
};

/* where the portal item (its table, standing on tile ix, iy) leads */
Destination destination_of(const TomlTable &item, int ix, int iy);
/* sets the destination in the form the driver keeps it; false when the server decides it */
bool set_destination(TomlTable &item, int ix, int iy, int x, int y);

/* what a portal is, for grouping: the first that fits */
enum class LinkGroup {
    HoleLadder, /* ladders and holes (the ladder driver), almost always in pairs */
    Disguised,  /* a floor tile or carpet that is really a portal: one end does not block the way */
    Portal,     /* a blocking object that leads to another: magic portals, doors, fires in bowls */
    FloorTrap,  /* a trap you step on, and the wall portal that leads back */
    OneWay,     /* no portal stands near where it leads (an exit to the temple, a fall) */
    Server,     /* where it leads is up to the server: the labyrinth entrance, lab portals, gates */
    Paid        /* a shrine that teleports for money */
};
inline constexpr int LINK_GROUPS = 7;
const char *link_group_name(LinkGroup g);

enum class LinkProblem {
    None,
    OffMap,  /* leads to 0,0 or off the map */
    Blocked, /* the tile it leads to blocks the way and so does everything round it: nobody can arrive */
    NoReturn /* another portal stands there, but none leads back, neither straight away nor round through further rooms */
};

struct Link {
    int item = -1; /* index into map.items */
    Destination dest;
    std::vector<int> partners; /* the portals standing near where it leads */
    std::vector<int> returns;  /* ... of those, the ones that lead back near it */
    std::vector<int> round;    /* with no `returns`: the portals to take in turn after arriving to get back */
    bool exam_exit = false;    /* it lands by a portal that solves a lab: the server takes the player on from there */
    LinkGroup group = LinkGroup::OneWay;
    LinkProblem problem = LinkProblem::None;
};

/* how near, in tiles, a portal's destination has to be to another portal for the two to be a pair */
inline constexpr int PAIR_RADIUS = 3;
/* how far, in tiles, a player is followed on foot from where a portal lands to the next portal of a way round */
inline constexpr int WALK_RADIUS = 64;

/* every portal on the map with where it leads (in item order). The walk for a way round is slow enough to matter
   every frame, so only the links that would be flagged without one get it, and the portal on item `asked` */
std::vector<Link> portal_links(const MapData &map, int asked = -1);
/* the links whose destination is within `radius` tiles of (x, y) */
std::vector<int> links_leading_to(const std::vector<Link> &links, int x, int y, int radius = 0);
/* the free tile nearest to (x, y) (not its own tile) that does not block the way, within 2 tiles; false when none.
   `taken` are tiles that are not free yet but are about to be (the ends of a pair being made) */
bool landing_next_to(const MapData &map, int x, int y, int &lx, int &ly,
                     const std::vector<std::pair<int, int>> &taken = {});
/* whether the tile blocks the way (the tile's flag or an item on it) */
bool tile_blocks(const MapData &map, int x, int y);

/* What the guided creation places: a recipe names the two ends by the item driver their templates have and starts with
   a template for each (by number; when the content has none, the first template with the driver). A recipe with
   no second end is a one way link: the second click only says where it leads. */
struct PortalRecipe {
    const char *name;
    const char *what;
    int driver_a, driver_b;   /* item driver of each end's template; driver_b 0 = one way */
    int default_a, default_b; /* template numbers */
};
extern const PortalRecipe PORTAL_RECIPES[];
extern const int PORTAL_RECIPE_COUNT;

#endif
