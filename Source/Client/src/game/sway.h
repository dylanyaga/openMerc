/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Plants that sway in the wind (GPU only). The map's object sprite numbers that move, by how they move; every other
   sprite stays still. The group and a per-tile phase travel in the sprite's effect word (bits 12..13, and the tile's place in the travelling wave in bits 14..15 and 28..31); sprite.frag moves clumps of the
   picture by whole pixels. */
#pragma once

enum SwayGroup {
    SWAY_NONE = 0,
    SWAY_TREE = 1,
    SWAY_BUSH = 2, /* no sprite is listed yet: shorter crowns without a trunk */
    SWAY_PLANT = 3
};

constexpr unsigned SWAY_SHIFT = 12; /* the group, 2 bits */
constexpr unsigned SWAY_PHASE_SHIFT =
        28; /* the low 4 bits of the tile's place (x * 4 + y) & 63; the high 2 are at bit 14 */

constexpr int sway_group(int sprite)
{
    switch (sprite) {
    case 320:
    case 356:
    case 358:
    case 360:
    case 362: /* palms */
    case 1238:
    case 884: /* round trees */
    case 1240:
    case 882:
    case 1114: /* conifers */
    case 1116: /* bare tree */
    case 1112:
    case 880: /* more round trees */
        return SWAY_TREE;
    case 350:
    case 352:
    case 354:
    case 340:
    case 342:
    case 348: /* flowers and tall grass */
    case 311:
    case 313:
    case 315:
    case 1154:
    case 1155:
    case 1236:
    case 1234:
    case 637:
    case 638:
    case 310:
    case 314:
    case 312:
    case 322:
    case 1256:
    case 1254:
    case 1258:
    case 336:
        return SWAY_PLANT;
    default:
        return SWAY_NONE;
    }
}

/* the effect bits for a sprite on tile (x, y) of the world: none for what stays still */
constexpr unsigned sway_bits(int sprite, int world_x, int world_y)
{
    const int group = sway_group(sprite);

    if (!group) {
        return 0;
    }
    return ((unsigned)group << SWAY_SHIFT) | (((unsigned)(world_x * 4 + world_y) & 15u) << SWAY_PHASE_SHIFT) |
           ((((unsigned)(world_x * 4 + world_y) >> 4) & 3u) << 14);
}
