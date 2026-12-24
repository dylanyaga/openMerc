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
 * Item driver numbers: struct item's driver field (data.h) selects the
 * item's kind (game/items/item_kind.h): what it does when used
 * (Item::use), stepped on (Item::step_on), when it expires, and its look
 * text. The meaning of the
 * item's data[] slots depends on the driver.
 *
 * The values are stored in the world (world.db, content/): never renumber. Names follow what the
 * driver does and the item templates that use it.
 */
#ifndef OPENMERC_ITEMDRIVERS_H
#define OPENMERC_ITEMDRIVERS_H

enum {
    IDR_NONE = 0,             /* no special behaviour */
    IDR_CREATEITEM = 1,       /* chests, flowers: hand out an item */
    IDR_DOOR = 2,             /* doors (locked, unlocked) */
    IDR_LOCKPICK = 3,         /* lock pick (used on a door) */
    IDR_POTION = 4,           /* flasks and potions: mixing */
    IDR_STONESWORD = 5,       /* the stone with the sword */
    IDR_TELEPORT = 6,         /* portals, ladders, doors that move you */
    IDR_TOMB = 7,             /* tombstone holding a dead player's items */
    IDR_SKILLSCROLL = 8,      /* scrolls of heal, rest, ...: raise a skill */
    IDR_CRYSTAL = 9,          /* green crystal */
    IDR_ATTRIBSCROLL = 10,    /* scrolls of braveness, strength, ...: raise an attribute */
    IDR_HPSCROLL = 11,        /* scroll of hitpoints */
    IDR_ENDSCROLL = 12,       /* scroll of endurance */
    IDR_MANASCROLL = 13,      /* scroll of mana */
    IDR_NECKLACE = 14,        /* leather necklace + lizard's teeth */
    IDR_LABYRINTH = 15,       /* portal into the labyrinth */
    IDR_LADDER = 16,          /* holes and ladders */
    IDR_EYECOLLECTOR = 17,    /* ratling / greenling eye collector */
    IDR_SKUAWEAPON = 18,      /* Skua's weapons: not for the purple */
    IDR_LEVER = 19,           /* levers (and a picture) */
    IDR_INVISDOOR = 20,       /* invisible door (use_door) */
    IDR_SPAWN = 21,           /* huge skull, golden candle: spawn NPCs */
    IDR_STONEPILE = 22,       /* stone pile */
    IDR_TELEPORTSCROLL = 23,  /* tavern scroll etc. */
    IDR_RINGPART = 24,        /* gold/silver ring and pieces: build a ring */
    IDR_MINEWALL = 25,        /* mine wall */
    IDR_MINEWALLFAST = 26,    /* mine wall, fast */
    IDR_SKULL = 27,           /* skulls (mine respawn) */
    IDR_GARGOYLE = 28,        /* statuette of gargoyle */
    IDR_GRAVE = 29,           /* grave */
    IDR_WATERPOT = 30,        /* water pot */
    IDR_HOLYWATER = 31,       /* mug of holy water (hurts undead) */
    IDR_AMULETPART = 32,      /* part of an amulet */
    IDR_PENTAGRAM = 33,       /* pentagram (pentagram quest) */
    IDR_SEYANSHRINE = 34,     /* the Seyan'du shrines */
    IDR_SEYANDOOR = 35,       /* Seyan'du door */
    IDR_LAB13GATE1 = 36,      /* magic gate 1 in lab 13 (step) */
    IDR_TRAP = 37,            /* traps (step) */
    IDR_LAB13GATE2 = 38,      /* magic gate 2 in lab 13, clan pentagram (step) */
    IDR_PURPLEWEAPON = 39,    /* the Purple One's weapons: purple only */
    IDR_SEYANSWORD = 40,      /* sword of Seyan'du */
    IDR_SHRINE = 41,          /* shrine */
    IDR_TREASURECHEST = 42,   /* treasure chests (use_create_item3) */
    IDR_SPIDERWEB = 43,       /* spider's web */
    IDR_KILLUNDEAD = 44,      /* staff of kill undead */
    IDR_SEYANPORTAL = 45,     /* Seyan'du portal */
    IDR_TELEPORT3 = 46,       /* magic portals (teleport3) */
    IDR_ARENAGATE = 47,       /* arena portal (step) */
    IDR_SPELLSCROLL = 48,     /* bless of Skua etc.: cast a spell */
    IDR_BLOODPENTA = 49,      /* Black Stronghold blood pentagram */
    IDR_PRISONER = 50,        /* prisoner: creates an NPC */
    IDR_BSCOIN = 51,          /* Black Stronghold coin parts (rotate) */
    IDR_PERSONAL = 52,        /* personal item: only its owner can use it */
    IDR_PERSONALCHEST = 53,   /* hands out a personal item */
    IDR_ATTACKTRIGGER = 54,   /* Black Stronghold silver candle */
    IDR_SHRINEOFCHANGE = 55,  /* shrine of change */
    IDR_GREENBALL = 56,       /* greenling green ball */
    IDR_EXPLORERPOINT = 57,   /* explorer points */
    IDR_GROLM = 58,           /* statuette of Grolm */
    IDR_GOLDCHEST = 59,       /* treasure chest with gold */
    IDR_ICE = 60,             /* ice egg, ice cloak (melt) */
    IDR_LAB8KEY = 61,         /* lab 8 key parts */
    IDR_FLOORPORTAL = 62,     /* floor trap portals (step) */
    IDR_LAB8SHRINE = 63,      /* lab 8 shrines with gems */
    IDR_LAB8MONEYSHRINE = 64, /* lab 8 shrine for the portal (offer money) */
    IDR_LAB9SWITCH = 65,      /* lab 9 switches */
    IDR_LAB9DOOR = 66,        /* lab 9 one-way doors */
    IDR_TRASHCAN = 67,        /* trash can */
    IDR_SOULSTONE = 68,       /* soulstones */
    IDR_CAMPFIRE = 69,        /* campfire (step: fire floor) */
    IDR_CANDLE = 70,          /* candles */
    IDR_QUESTITEM = 71,       /* something a quest asks for: there only for the player on it */

    IDR_COUNT /* one past the highest driver number */
};

/*
 * data[] slots per driver (IDD_<driver>_<what>). Unlisted slots are unused
 * by that driver; "template" = an item or character template number,
 * "position" = x + y*MAPX.
 */
enum {
    /* IDR_DOOR, IDR_INVISDOOR (also hard-coded item 15220, the lab 13 doors) */
    IDD_DOOR_KEY = 0,       /* key template; 0 = no lock; DOOR_KEY_* below: no key opens it */
    IDD_DOOR_LOCKED = 1,    /* locked (set when closed with the key) */
    IDD_DOOR_PICKDIFF = 2,  /* lock-picking difficulty, 0 = can't be picked */
    IDD_DOOR_KEYVANISH = 3, /* the key is used up */
    /* IDR_LOCKPICK */
    IDD_LOCKPICK_BONUS = 0, /* added to the lock-picking skill */
    /* IDR_CREATEITEM, IDR_PERSONALCHEST, IDR_ATTACKTRIGGER */
    IDD_CREATE_TEMPLATE = 0, /* item handed out */
    IDD_CREATE_PERSONAL = 1, /* IDR_PERSONALCHEST: bind the item to its taker */
    /* IDR_PERSONAL */
    IDD_PERSONAL_OWNER = 0, /* owner (cn), 0 = not bound yet */
    /* IDR_QUESTITEM */
    IDD_QUESTITEM_OWNER = 0, /* the player it is for (cn) */
    /* IDR_GOLDCHEST */
    IDD_GOLDCHEST_AMOUNT = 0, /* gold handed out */
    /* IDR_WATERPOT */
    IDD_WATERPOT_TEMPLATE = 0, /* item handed out */
    IDD_WATERPOT_NEEDS = 1,    /* item template needed in hand */
    /* IDR_NECKLACE */
    IDD_NECKLACE_MAXTEMP = 0, /* last template of the chain: full */
    /* IDR_STONESWORD */
    IDD_STONESWORD_TEMPLATE = 0, /* item handed out */
    /* IDR_TELEPORT, IDR_TELEPORT3, IDR_SEYANPORTAL, IDR_FLOORPORTAL */
    IDD_TELE_X = 0, /* destination */
    IDD_TELE_Y = 1,
    IDD_TELE_LAB = 2,    /* IDR_TELEPORT: lab solved by taking it (0 = plain teleport) */
    IDD_TELE_LABEXP = 3, /* IDR_TELEPORT: experience for solving it */
    /* IDR_TELEPORTSCROLL (also the lag scroll given at logout) */
    IDD_TSCROLL_X = 0, /* destination */
    IDD_TSCROLL_Y = 1,
    IDD_TSCROLL_LAGTIME = 2, /* lag scroll: tick of the logout, 0 = plain scroll */
    /* recall spell items (temp SK_RECALL) */
    IDD_RECALL_X = 0, /* destination */
    IDD_RECALL_Y = 1,
    /* IDR_LADDER */
    IDD_LADDER_DX = 0, /* destination relative to the ladder */
    IDD_LADDER_DY = 1,
    /* IDR_TOMB */
    IDD_TOMB_BODY = 0, /* the body (cn) whose items it holds */
    /* IDR_SKILLSCROLL */
    IDD_SCROLL_SKILL = 0,   /* skill number */
    IDD_SCROLL_NEWONLY = 1, /* only teaches the skill, can't raise it */
    /* IDR_ATTRIBSCROLL */
    IDD_SCROLL_ATTRIB = 0, /* attribute number */
    /* IDR_HPSCROLL, IDR_ENDSCROLL, IDR_MANASCROLL */
    IDD_SCROLL_AMOUNT = 0,
    /* IDR_CRYSTAL */
    IDD_CRYSTAL_GROUP = 0, /* NPC group it keeps populated */
    IDD_CRYSTAL_COUNT = 1, /* wanted number of NPCs */
    /* IDR_SKULL */
    IDD_SKULL_GROUP = 0,    /* NPC group */
    IDD_SKULL_TEMPLATE = 1, /* character template spawned */
    IDD_SKULL_MAX = 2,      /* max number alive */
    IDD_SKULL_WALL1ST = 3,  /* 3-9: positions of mine walls that must stand */
    /* IDR_EYECOLLECTOR */
    IDD_EYES_NEED1ST = 0, /* 0-8: eye templates still missing */
    IDD_EYES_RESULT = 9,  /* template of the finished item */
    /* IDR_SKUAWEAPON, IDR_PURPLEWEAPON */
    IDD_WEAPON_SPELLSPRITE = 0, /* sprite of the protection spell, 0 = default */
    IDD_WEAPON_SPELLTEMP = 1,   /* spell template, 0 = default */
    IDD_WEAPON_REPLACE = 2,     /* template of the common weapon it is replaced by */
    /* IDR_LEVER */
    IDD_LEVER_TARGET = 0, /* position of the item it switches */
    /* IDR_SPAWN */
    IDD_SPAWN_NEEDS = 1,    /* item template needed in hand, 0 = none */
    IDD_SPAWN_TEMPLATE = 2, /* character template spawned */
    /* IDR_STONEPILE */
    IDD_PILE_LEVEL = 0, /* what can be found */
    /* IDR_GRAVE */
    IDD_GRAVE_SPAWNED = 0, /* the character it spawned last */
    /* IDR_GRAVE, IDR_SPIDERWEB, IDR_GREENBALL, IDR_CRYSTAL */
    IDD_CHOICE1ST = 4, /* 4-8: character templates it picks from; all 0 = the built-in ones (nests: 4-6 only) */
    IDD_CHOICE_LAST = 8,
    /* IDR_SPIDERWEB, IDR_GREENBALL */
    IDD_NEST_CHOICE_LAST = 6,
    IDD_NEST_GUARDS = 7,  /* guards it keeps, 1-3; 0 = 3 */
    IDD_NEST_SECONDS = 8, /* average seconds until a missing guard is made anew; 0 = the built-in pace */
    /* IDR_MINEWALL, IDR_MINEWALLFAST */
    IDD_MINE_NEXT = 0,    /* template it turns into when broken */
    IDD_MINE_HP = 1,      /* strength left */
    IDD_MINE_STATE = 2,   /* returned to the miner (mine_state) */
    IDD_MINE_REBUILD = 3, /* rebuilt after 15 minutes */
    /* IDR_SOULSTONE */
    IDD_SOUL_RANK = 0,
    IDD_SOUL_EXP = 1, /* experience it holds */
    /* IDR_PENTAGRAM */
    IDD_PENTA_NUMBER = 0,    /* pentagram number */
    IDD_PENTA_ACTIVATOR = 8, /* who activated it (cn) */
    IDD_PENTA_LEVEL = 9,     /* difficulty level (picks the enemies) */
    /* IDR_SEYANSHRINE */
    IDD_SEYANSHRINE_BIT = 0, /* its bit in seyan_shrines */
    /* IDR_SEYANSWORD */
    IDD_SEYANSWORD_OWNER = 0, /* owner (cn), 0 = none */
    /* IDR_SPELLSCROLL */
    IDD_SPELL_SPELL = 0, /* skill number of the spell */
    IDD_SPELL_POWER = 1,
    IDD_SPELL_CHARGES = 2,
    /* IDR_BLOODPENTA */
    IDD_BLOODPENTA_STATE = 0,  /* animation step, 0 = inactive */
    IDD_BLOODPENTA_SPRITE = 1, /* first sprite */
    /* IDR_PRISONER */
    IDD_PRISONER_TEMPLATE = 0, /* character template created */
    /* IDR_BSCOIN */
    IDD_COIN_SPRITE = 0,   /* first sprite */
    IDD_COIN_ROTATION = 1, /* 0-3 */
    /* IDR_LAB8KEY */
    IDD_L8KEY_FITS1 = 0,   /* part template that fits */
    IDD_L8KEY_RESULT1 = 1, /* template of the joined parts */
    IDD_L8KEY_FITS2 = 2,   /* the other part that fits */
    IDD_L8KEY_RESULT2 = 3,
    /* IDR_LAB8SHRINE */
    IDD_L8SHRINE_OFFER = 0, /* item template to offer */
    IDD_L8SHRINE_GIFT = 1,  /* item template given for it */
    /* IDR_LAB8MONEYSHRINE */
    IDD_MONEYSHRINE_PRICE = 0,
    IDD_MONEYSHRINE_X = 1, /* destination */
    IDD_MONEYSHRINE_Y = 2,
    /* IDR_LAB9SWITCH */
    IDD_LAB9SWITCH_BANK = 0, /* switch bank number (1-) */
    IDD_LAB9SWITCH_STATE = 1,
    /* IDR_LAB9DOOR */
    IDD_LAB9DOOR_CLOSED = 1,
    IDD_LAB9DOOR_BANK = 3, /* switch bank that opens it */
    /* IDR_EXPLORERPOINT */
    IDD_EXPLORE_FLAGS1ST = 0, /* 0-3: bits set in explored..+3 */
    IDD_EXPLORE_EXP = 4,      /* experience (average) */
    /* IDR_GREENBALL */
    IDD_GREENBALL_KIND = 0, /* greenling spawned: template CT_GREENLING1ST + this */
    /* IDR_HOLYWATER */
    IDD_HOLYWATER_DAMAGE = 0, /* damage to undead */
    /* IDR_TRAP */
    IDD_TRAP_TYPE = 0, /* 0 = arrow, ... (start_trap) */
    IDD_TRAP_LINK = 1, /* position of the item it triggers, 0 = itself */
    /* IDR_ARENAGATE */
    IDD_ARENA_SPAWN = 0, /* position where the monster appears */
    IDD_ARENA_FROM = 1,  /* arena area: top left position */
    IDD_ARENA_TO = 2,    /* bottom right */
    /* any item with IF_HIDDEN */
    IDD_HIDDEN_DIFFICULTY = 9, /* added to the search difficulty */
};

/* IDD_DOOR_KEY values above the templates: no key opens these doors */
enum {
    DOOR_KEY_SPECIAL = 65500, /* this and above */
    DOOR_KEY_NEVER = 65500,   /* no key unlocks it (the game still can) */
    DOOR_KEY_STAR = 65501,    /* Black Stronghold: the coins show one star part, the rest empty */
    DOOR_KEY_CIRCLE = 65502,  /* Black Stronghold: the coins show one circle part, the rest empty */
};

#endif
