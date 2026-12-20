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

/* the item drivers (Server/src/core/itemdrivers.h) the families are made of */
namespace driver {
inline constexpr int CREATEITEM = 1, DOOR = 2, STONESWORD = 5, WATERPOT = 30, TREASURECHEST = 42, PERSONALCHEST = 53,
                     ATTACKTRIGGER = 54, GOLDCHEST = 59, CRYSTAL = 9, TELEPORT = 6, LABYRINTH = 15, LADDER = 16,
                     SPAWN = 21, SKULL = 27, GRAVE = 29, PENTAGRAM = 33, LAB13GATE1 = 36, LAB13GATE2 = 38,
                     SPIDERWEB = 43, SEYANPORTAL = 45, TELEPORT3 = 46, ARENAGATE = 47, PRISONER = 50, GREENBALL = 56,
                     FLOORPORTAL = 62, LAB8MONEYSHRINE = 64, SEYANSHRINE = 34, SEYANDOOR = 35, EXPLORERPOINT = 57;
} // namespace driver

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

/* the pentagram's data slots (IDD_PENTA_*) */
inline constexpr size_t PENTA_NUMBER = 0, PENTA_LEVEL = 9;

#endif
