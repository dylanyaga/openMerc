/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/portals.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace {

constexpr size_t SLOT_X = 0, SLOT_Y = 1, SLOT_LAB = 2, SLOT_SHRINE_X = 1, SLOT_SHRINE_Y = 2;
constexpr int64_t IF_MOVEBLOCK_BIT = 1;

/* a signed offset as the server keeps it: an unsigned 32 bit number */
int signed_offset(int64_t stored)
{
    return (int)(int32_t)(uint32_t)stored;
}

int64_t stored_offset(int offset)
{
    return (int64_t)(uint32_t)(int32_t)offset;
}

bool near_tile(int ax, int ay, int bx, int by, int radius)
{
    return std::abs(ax - bx) <= radius && std::abs(ay - by) <= radius;
}

} // namespace

Destination destination_of(const TomlTable &item, int ix, int iy)
{
    Destination d;

    switch (table_int(item, "driver")) {
    case driver::TELEPORT:
        if (item_slot(item, SLOT_LAB)) {
            d.kind = DestKind::LabExam;
            return d;
        }
        [[fallthrough]];
    case driver::SEYANPORTAL:
    case driver::TELEPORT3:
    case driver::FLOORPORTAL:
        d.kind = DestKind::Absolute;
        d.x = (int)item_slot(item, SLOT_X);
        d.y = (int)item_slot(item, SLOT_Y);
        return d;
    case driver::LAB8MONEYSHRINE:
        d.kind = DestKind::Absolute;
        d.x = (int)item_slot(item, SLOT_SHRINE_X);
        d.y = (int)item_slot(item, SLOT_SHRINE_Y);
        return d;
    case driver::LADDER:
        d.kind = DestKind::Relative;
        d.x = ix + signed_offset(item_slot(item, SLOT_X));
        d.y = iy + signed_offset(item_slot(item, SLOT_Y));
        return d;
    default:
        d.kind = DestKind::Server;
        return d;
    }
}

bool set_destination(TomlTable &item, int ix, int iy, int x, int y)
{
    const Destination now = destination_of(item, ix, iy);

    if (!now.editable()) {
        return false;
    }
    if (now.kind == DestKind::Relative) {
        set_item_slot(item, SLOT_X, stored_offset(x - ix));
        set_item_slot(item, SLOT_Y, stored_offset(y - iy));
    } else if (table_int(item, "driver") == driver::LAB8MONEYSHRINE) {
        set_item_slot(item, SLOT_SHRINE_X, x);
        set_item_slot(item, SLOT_SHRINE_Y, y);
    } else {
        set_item_slot(item, SLOT_X, x);
        set_item_slot(item, SLOT_Y, y);
    }
    return true;
}

const char *link_group_name(LinkGroup g)
{
    static const char *const names[LINK_GROUPS] = {"Holes and ladders",
                                                   "Disguised floor tiles and objects",
                                                   "Portals",
                                                   "Floor traps",
                                                   "One way",
                                                   "Decided by the server",
                                                   "Paid"};

    return names[(int)g];
}

bool tile_blocks(const MapData &map, int x, int y)
{
    if (!MapData::inside(x, y) || (map.at(x, y).flags & 1u)) {
        return true;
    }
    const int it = map.item_at(x, y);

    return it >= 0 && (table_int(map.items[(size_t)it].table, "flags") & IF_MOVEBLOCK_BIT);
}

namespace {

/* the links whose portal can be walked to from (x, y): a fill over free tiles and doors, within WALK_RADIUS */
std::vector<int> in_walking_reach(const MapData &map, const std::vector<Link> &links, std::vector<signed char> &stops,
                                  int x, int y)
{
    constexpr int side = 2 * WALK_RADIUS + 1;
    std::vector<char> seen(side * side, 0);
    std::vector<std::pair<int, int>> todo = {{x, y}};
    std::vector<int> out;

    seen[WALK_RADIUS * side + WALK_RADIUS] = 1;
    while (!todo.empty()) {
        const auto [cx, cy] = todo.back();

        todo.pop_back();
        for (const auto &[dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            const int nx = cx + dx, ny = cy + dy;

            if (std::abs(nx - x) > WALK_RADIUS || std::abs(ny - y) > WALK_RADIUS || !MapData::inside(nx, ny)) {
                continue;
            }
            char &was = seen[(size_t)((ny - y + WALK_RADIUS) * side + nx - x + WALK_RADIUS)];
            const int item = map.item_at(nx, ny);

            if (was || (map.at(nx, ny).flags & 1u)) {
                continue;
            }
            if (item >= 0 && stops[(size_t)item] < 0) { /* looked up once: an item's table is slow to read */
                const TomlTable &t = map.items[(size_t)item].table;

                stops[(size_t)item] =
                        (table_int(t, "flags") & IF_MOVEBLOCK_BIT) && table_int(t, "driver") != driver::DOOR;
            }
            if (item < 0 || !stops[(size_t)item]) {
                was = 1;
                todo.push_back({nx, ny});
            }
        }
    }
    /* a portal is used from the tile next to it, diagonals too */
    for (size_t i = 0; i < links.size(); i++) {
        const PlacedItem &p = map.items[(size_t)links[i].item];
        bool near = false;

        for (int dy = -1; dy <= 1 && !near; dy++) {
            for (int dx = -1; dx <= 1 && !near; dx++) {
                const int sx = p.x + dx - x + WALK_RADIUS, sy = p.y + dy - y + WALK_RADIUS;

                near = sx >= 0 && sy >= 0 && sx < side && sy < side && seen[(size_t)(sy * side + sx)];
            }
        }
        if (near) {
            out.push_back((int)i);
        }
    }
    return out;
}

/* fills `round` for every link without a portal that leads straight back: the shortest chain of portals, each
   walked to from where the one before landed, that ends where the link's own portal can be walked to */
void find_ways_round(const MapData &map, std::vector<Link> &links, int asked)
{
    std::vector<std::vector<int>> reach(links.size());
    std::vector<char> known(links.size(), 0);
    std::vector<signed char> stops(map.items.size(), -1); /* whether an item is in the way; -1: not looked up */

    auto reach_of = [&](int i) -> const std::vector<int> & {
        if (!known[(size_t)i]) {
            const Destination &d = links[(size_t)i].dest;

            known[(size_t)i] = 1;
            if (d.editable() && MapData::inside(d.x, d.y)) {
                reach[(size_t)i] = in_walking_reach(map, links, stops, d.x, d.y);
            }
        }
        return reach[(size_t)i];
    };
    for (size_t start = 0; start < links.size(); start++) {
        Link &l = links[start];

        if (!l.returns.empty() || !l.dest.editable() || l.problem != LinkProblem::None ||
            (l.partners.empty() && l.item != asked)) {
            continue;
        }
        for (int next : reach_of((int)start)) {
            l.exam_exit |= links[(size_t)next].dest.kind == DestKind::LabExam;
        }
        std::vector<int> from(links.size(), -1), queue = {(int)start};
        int last = -1;

        from[start] = (int)start;
        for (size_t q = 0; q < queue.size() && last < 0; q++) {
            const int at = queue[q];

            for (int next : reach_of(at)) {
                if (from[(size_t)next] >= 0) {
                    continue;
                }
                from[(size_t)next] = at;
                queue.push_back(next);
                const std::vector<int> &there = reach_of(next);

                if (std::find(there.begin(), there.end(), (int)start) != there.end()) {
                    last = next;
                    break;
                }
            }
        }
        for (int at = last; at >= 0 && at != (int)start; at = from[(size_t)at]) {
            l.round.insert(l.round.begin(), links[(size_t)at].item);
        }
    }
}

} // namespace

std::vector<Link> portal_links(const MapData &map, int asked)
{
    std::vector<Link> out;

    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &p = map.items[i];

        if (p.deleted || family_of(p.table) != ItemFamily::Portal) {
            continue;
        }
        Link l;

        l.item = (int)i;
        l.dest = destination_of(p.table, p.x, p.y);
        out.push_back(l);
    }
    for (Link &l : out) {
        const PlacedItem &a = map.items[(size_t)l.item];

        if (l.dest.kind == DestKind::Absolute || l.dest.kind == DestKind::Relative) {
            if (!MapData::inside(l.dest.x, l.dest.y) || (l.dest.x == 0 && l.dest.y == 0)) {
                l.problem = LinkProblem::OffMap;
            } else if (tile_blocks(map, l.dest.x, l.dest.y)) { /* the server lands a player on the nearest free tile */
                int lx, ly;

                if (!landing_next_to(map, l.dest.x, l.dest.y, lx, ly)) {
                    l.problem = LinkProblem::Blocked;
                }
            }
            for (const Link &o : out) {
                const PlacedItem &b = map.items[(size_t)o.item];

                if (o.item == l.item || !near_tile(b.x, b.y, l.dest.x, l.dest.y, PAIR_RADIUS)) {
                    continue;
                }
                l.partners.push_back(o.item);
                if (o.dest.editable() && near_tile(o.dest.x, o.dest.y, a.x, a.y, PAIR_RADIUS)) {
                    l.returns.push_back(o.item);
                }
            }
        }
    }
    find_ways_round(map, out, asked);
    for (Link &l : out) {
        const TomlTable &t = map.items[(size_t)l.item].table;
        const int64_t drv = table_int(t, "driver");
        auto blocks = [&](int item) {
            return table_int(map.items[(size_t)item].table, "flags") & IF_MOVEBLOCK_BIT;
        };
        auto partner_is = [&](int64_t d) {
            return std::any_of(l.partners.begin(), l.partners.end(),
                               [&](int r) { return table_int(map.items[(size_t)r].table, "driver") == d; });
        };

        if (drv == driver::LAB8MONEYSHRINE) {
            l.group = LinkGroup::Paid;
        } else if (!l.dest.editable()) {
            l.group = LinkGroup::Server;
        } else if (drv == driver::FLOORPORTAL || partner_is(driver::FLOORPORTAL)) {
            l.group = LinkGroup::FloorTrap;
        } else if (drv == driver::LADDER) {
            l.group = LinkGroup::HoleLadder;
        } else if (l.partners.empty()) {
            l.group = LinkGroup::OneWay;
        } else if (!blocks(l.item) ||
                   std::any_of(l.partners.begin(), l.partners.end(), [&](int r) { return !blocks(r); })) {
            l.group = LinkGroup::Disguised;
        } else {
            l.group = LinkGroup::Portal;
        }
        if (l.problem == LinkProblem::None && l.returns.empty() && l.round.empty() && !l.exam_exit &&
            !l.partners.empty()) {
            l.problem = LinkProblem::NoReturn;
        }
    }
    return out;
}

std::vector<int> links_leading_to(const std::vector<Link> &links, int x, int y, int radius)
{
    std::vector<int> out;

    for (size_t i = 0; i < links.size(); i++) {
        if (links[i].dest.editable() && near_tile(links[i].dest.x, links[i].dest.y, x, y, radius)) {
            out.push_back((int)i);
        }
    }
    return out;
}

const PortalRecipe PORTAL_RECIPES[] = {
        {"Hole and ladder", "a hole you fall into and the ladder that climbs back out", driver::LADDER, driver::LADDER,
         248, 246},
        {"Magic portal and the way back", "two blocking portals that lead to each other", driver::TELEPORT,
         driver::TELEPORT, 179, 179},
        {"Disguised floor tile and ladder", "a floor tile that is really a portal, and the ladder back",
         driver::TELEPORT, driver::TELEPORT, 906, 313},
        {"Object and object", "two objects that lead to each other (a fire in a bowl, a barrel)", driver::TELEPORT,
         driver::TELEPORT, 797, 797},
        {"Floor trap and wall portal", "a trap you step on, and the wall portal that leads back", driver::FLOORPORTAL,
         driver::TELEPORT, 1014, 1023},
        {"One way", "a portal that leads to the tile you click second, with nothing there to lead back",
         driver::TELEPORT, 0, 179, 0},
};
const int PORTAL_RECIPE_COUNT = (int)(sizeof(PORTAL_RECIPES) / sizeof(PORTAL_RECIPES[0]));

bool landing_next_to(const MapData &map, int x, int y, int &lx, int &ly, const std::vector<std::pair<int, int>> &taken)
{
    static const int ORDER[][2] = {{0, 1},  {1, 0},  {0, -1},  {-1, 0},  {1, 1}, {1, -1}, {-1, 1}, {-1, -1},
                                   {0, 2},  {2, 0},  {0, -2},  {-2, 0},  {1, 2}, {2, 1},  {-1, 2}, {-2, 1},
                                   {1, -2}, {2, -1}, {-1, -2}, {-2, -1}, {2, 2}, {2, -2}, {-2, 2}, {-2, -2}};

    for (const auto &o : ORDER) {
        const std::pair<int, int> at(x + o[0], y + o[1]);

        if (!tile_blocks(map, at.first, at.second) && map.item_at(at.first, at.second) < 0 &&
            std::find(taken.begin(), taken.end(), at) == taken.end()) {
            lx = x + o[0];
            ly = y + o[1];
            return true;
        }
    }
    return false;
}
