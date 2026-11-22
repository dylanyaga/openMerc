/*
 * Item driver numbers: struct item's driver field (data.h) selects what an
 * item does when used (use_driver.cpp use_driver), stepped on
 * (step_driver), when it expires, and its look text. The meaning of the
 * item's data[] slots depends on the driver.
 *
 * Plain C enum so the C tools can use it too. The values are stored in the
 * data files (titem.dat, item.dat): never renumber. Names follow what the
 * driver does and the item templates that use it.
 */
#ifndef OPENMERC_ITEMDRIVERS_H
#define OPENMERC_ITEMDRIVERS_H

enum
{
	IDR_NONE            = 0,    /* no special behaviour */
	IDR_CREATEITEM      = 1,    /* chests, flowers: hand out an item */
	IDR_DOOR            = 2,    /* doors (locked, unlocked) */
	IDR_LOCKPICK        = 3,    /* lock pick (used on a door) */
	IDR_POTION          = 4,    /* flasks and potions: mixing */
	IDR_STONESWORD      = 5,    /* the stone with the sword */
	IDR_TELEPORT        = 6,    /* portals, ladders, doors that move you */
	IDR_TOMB            = 7,    /* tombstone holding a dead player's items */
	IDR_SKILLSCROLL     = 8,    /* scrolls of heal, rest, ...: raise a skill */
	IDR_CRYSTAL         = 9,    /* green crystal */
	IDR_ATTRIBSCROLL    = 10,   /* scrolls of braveness, strength, ...: raise an attribute */
	IDR_HPSCROLL        = 11,   /* scroll of hitpoints */
	IDR_ENDSCROLL       = 12,   /* scroll of endurance */
	IDR_MANASCROLL      = 13,   /* scroll of mana */
	IDR_NECKLACE        = 14,   /* leather necklace + lizard's teeth */
	IDR_LABYRINTH       = 15,   /* portal into the labyrinth */
	IDR_LADDER          = 16,   /* holes and ladders */
	IDR_EYECOLLECTOR    = 17,   /* ratling / greenling eye collector */
	IDR_SKUAWEAPON      = 18,   /* Skua's weapons: not for the purple */
	IDR_LEVER           = 19,   /* levers (and a picture) */
	IDR_INVISDOOR       = 20,   /* invisible door (use_door) */
	IDR_SPAWN           = 21,   /* huge skull, golden candle: spawn NPCs */
	IDR_STONEPILE       = 22,   /* stone pile */
	IDR_TELEPORTSCROLL  = 23,   /* tavern scroll etc. */
	IDR_RINGPART        = 24,   /* gold/silver ring and pieces: build a ring */
	IDR_MINEWALL        = 25,   /* mine wall */
	IDR_MINEWALLFAST    = 26,   /* mine wall, fast */
	IDR_SKULL           = 27,   /* skulls (mine respawn) */
	IDR_GARGOYLE        = 28,   /* statuette of gargoyle */
	IDR_GRAVE           = 29,   /* grave */
	IDR_WATERPOT        = 30,   /* water pot */
	IDR_HOLYWATER       = 31,   /* mug of holy water (hurts undead) */
	IDR_AMULETPART      = 32,   /* part of an amulet */
	IDR_PENTAGRAM       = 33,   /* pentagram (pentagram quest) */
	IDR_SEYANSHRINE     = 34,   /* the Seyan'du shrines */
	IDR_SEYANDOOR       = 35,   /* Seyan'du door */
	IDR_LAB13GATE1      = 36,   /* magic gate 1 in lab 13 (step) */
	IDR_TRAP            = 37,   /* traps (step) */
	IDR_LAB13GATE2      = 38,   /* magic gate 2 in lab 13, clan pentagram (step) */
	IDR_PURPLEWEAPON    = 39,   /* the Purple One's weapons: purple only */
	IDR_SEYANSWORD      = 40,   /* sword of Seyan'du */
	IDR_SHRINE          = 41,   /* shrine */
	IDR_TREASURECHEST   = 42,   /* treasure chests (use_create_item3) */
	IDR_SPIDERWEB       = 43,   /* spider's web */
	IDR_KILLUNDEAD      = 44,   /* staff of kill undead */
	IDR_SEYANPORTAL     = 45,   /* Seyan'du portal */
	IDR_TELEPORT3       = 46,   /* magic portals (teleport3) */
	IDR_ARENAGATE       = 47,   /* arena portal (step) */
	IDR_SPELLSCROLL     = 48,   /* bless of Skua etc.: cast a spell */
	IDR_BLOODPENTA      = 49,   /* Black Stronghold blood pentagram */
	IDR_PRISONER        = 50,   /* prisoner: creates an NPC */
	IDR_BSCOIN          = 51,   /* Black Stronghold coin parts (rotate) */
	IDR_PERSONAL        = 52,   /* personal item: only its owner can use it */
	IDR_PERSONALCHEST   = 53,   /* hands out a personal item */
	IDR_ATTACKTRIGGER   = 54,   /* Black Stronghold silver candle */
	IDR_SHRINEOFCHANGE  = 55,   /* shrine of change */
	IDR_GREENBALL       = 56,   /* greenling green ball */
	IDR_EXPLORERPOINT   = 57,   /* explorer points */
	IDR_GROLM           = 58,   /* statuette of Grolm */
	IDR_GOLDCHEST       = 59,   /* treasure chest with gold */
	IDR_ICE             = 60,   /* ice egg, ice cloak (melt) */
	IDR_LAB8KEY         = 61,   /* lab 8 key parts */
	IDR_FLOORPORTAL     = 62,   /* floor trap portals (step) */
	IDR_LAB8SHRINE      = 63,   /* lab 8 shrines with gems */
	IDR_LAB8MONEYSHRINE = 64,   /* lab 8 shrine for the portal (offer money) */
	IDR_LAB9SWITCH      = 65,   /* lab 9 switches */
	IDR_LAB9DOOR        = 66,   /* lab 9 one-way doors */
	IDR_TRASHCAN        = 67,   /* trash can */
	IDR_SOULSTONE       = 68,   /* soulstones */
	IDR_CAMPFIRE        = 69,   /* campfire (step: fire floor) */
	IDR_CANDLE          = 70,   /* candles */
};

#endif
