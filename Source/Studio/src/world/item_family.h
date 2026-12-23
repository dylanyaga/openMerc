/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The families of placed items that have a workflow of their own: pentagrams, portals (everything that takes you
   somewhere), spawners (everything that calls creatures up), loot (everything that hands out items), experience poles
   and the Seyan'Du shrines. The Items workflow edits only the rest. A family is told by the item's driver; the table
   in item_family.cpp is the whole definition. */
#ifndef STUDIO_ITEM_FAMILY_H
#define STUDIO_ITEM_FAMILY_H

#include <cstddef>
#include <cstdint>
#include "Common/itemdrivers.h"
#include "world/record_file.h"

enum class ItemFamily {
    Plain,
    Pentagram,
    Portal,
    Spawner,
    Loot,
    Pole,  /* an experience pole (the server's explorer point): a bit of its own and an average experience */
    Shrine /* a shrine of Kwai: a bit of its own in the Seyan'Du sword's tally */
};

/* the family an item driver belongs to */
ItemFamily family_of_driver(int driver);
/* the family of a placed item or an item template, by its table's driver */
ItemFamily family_of(const TomlTable &item);
const char *family_name(ItemFamily f);

/* data[slot] of an item record (0 when the table has none) */
int64_t item_slot(const TomlTable &item, size_t slot);
/* data[slot] = v, the array grown to the server's ten slots */
void set_item_slot(TomlTable &item, size_t slot, int64_t v);
inline constexpr size_t ITEM_SLOTS = 10;

#endif
