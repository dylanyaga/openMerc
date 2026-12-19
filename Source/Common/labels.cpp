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
 * Labels for the admin app's editors (Common/labels.h): the old web editor's
 * names for the data[] and text[] slots and the worn places (acct.c), and
 * the flag bits of data.h. Generated from those files (by a one-off
 * script); keep in step with them by hand.
 */
#include "Common/labels.h"

const char *const label_attrib[MAXATTRIB] = {
        "Braveness", "Willpower", "Intuition", "Agility", "Strength",
};

const char *const label_worn[MAXWORN] = {
        "Head",      "Neck",       "Body", "Arms", "Belt", "Legs", "Feet", "Left Hand", "Right Hand", "Cloak",
        "Left Ring", "Right Ring", "",     "",     "",     "",     "",     "",          "",           "",
};

const BitName bits_char_flags[] = {
        {0, "CF_IMMORTAL", "will not suffer any damage"},
        {1, "CF_GOD", "may issue #god commands"},
        {2, "CF_CREATOR", "may use #build"},
        {3, "CF_BUILDMODE", "does use #build"},
        {4, "CF_RESPAWN", "will respawn after death - not for players"},
        {5, "CF_PLAYER", "is a player"},
        {6, "CF_NEWUSER", "new account created. player may change name"},
        {8, "CF_NOTELL", "tell will only work on him if used by a god"},
        {9, "CF_NOSHOUT", "shout will only work in him if used by a god"},
        {10, "CF_MERCHANT", "will sell his inventory if looked at"},
        {11, "CF_STAFF", "member of the staff"},
        {12, "CF_NOHPREG", "no hp regeneration"},
        {13, "CF_NOENDREG", "no end regeneration"},
        {14, "CF_NOMANAREG", "no mana regeneration"},
        {15, "CF_INVISIBLE", "character is completely invisible"},
        {16, "CF_INFRARED", "sees in the dark"},
        {17, "CF_BODY", "dead body"},
        {18, "CF_NOSLEEP", "stay awake all the time"},
        {19, "CF_UNDEAD", "is undead, can be killed with holy water"},
        {20, "CF_NOMAGIC", "no magic zone"},
        {21, "CF_STONED", "turned to stone due to lag"},
        {22, "CF_USURP", "NPC is being played by player"},
        {23, "CF_IMP", "may impersonate monsters"},
        {24, "CF_SHUTUP", "player is unable to talk till next day"},
        {25, "CF_NODESC", "player cannot change his description"},
        {26, "CF_PROF", "profiler listing"},
        {27, "CF_SIMPLE", "uses simple animation system (move, turn, 1 attack)"},
        {28, "CF_KICKED", "player got kicked, may not login again for a certain time"},
        {29, "CF_NOLIST", "dont list character in top ten"},
        {30, "CF_NOWHO", "don't list character in #WHO"},
        {31, "CF_SPELLIGNORE", "ignore spells cast on me"},
        {32, "CF_CCP", "does not log out: an imp's own body while usurping, or set by #ccp"},
        {33, "CF_SAFE", "safety measures for gods"},
        {34, "CF_NOSTAFF", "#stell will only work if flag off"},
        {35, "CF_POH", "clan purples of honor"},
        {36, "CF_POH_LEADER", "clan purples of honor"},
        {37, "CF_THRALL", "is enthralled NPC"},
        {38, "CF_LABKEEPER", "is labkeeper"},
        {39, "CF_ISLOOTING", "is currently looting a grave"},
        {40, "CF_GOLDEN", "is on \"golden list\" aka good player"},
        {41, "CF_BLACK", "is on \"black list\" aka bad player"},
        {42, "CF_PASSWD", "has passwd set"},
        {43, "CF_UPDATE", "client side update needed"},
        {44, "CF_SAVEME", "save this player to disk"},
        {45, "CF_GREATERGOD", "greater god"},
        {46, "CF_GREATERINV", "no one sees me, ever"},
        {-1, nullptr, nullptr},
};

const BitName bits_kindred[] = {
        {0, "KIN_MERCENARY", ""},
        {1, "KIN_SEYAN_DU", ""},
        {2, "KIN_PURPLE", ""},
        {3, "KIN_MONSTER", ""},
        {4, "KIN_TEMPLAR", ""},
        {5, "KIN_ARCHTEMPLAR", ""},
        {6, "KIN_HARAKIM", ""},
        {7, "KIN_MALE", ""},
        {8, "KIN_FEMALE", ""},
        {9, "KIN_ARCHHARAKIM", ""},
        {10, "KIN_WARRIOR", "arch-merc, warrior"},
        {11, "KIN_SORCERER", "arch-merc, sorcerer"},
        {-1, nullptr, nullptr},
};

const BitName bits_item_flags[] = {
        {0, "IF_MOVEBLOCK", ""},
        {1, "IF_SIGHTBLOCK", ""},
        {2, "IF_TAKE", ""},
        {3, "IF_MONEY", ""},
        {4, "IF_LOOK", ""},
        {5, "IF_LOOKSPECIAL", ""},
        {6, "IF_SPELL", ""},
        {7, "IF_NOREPAIR", ""},
        {8, "IF_ARMOR", "is a piece of armor"},
        {9, "IF_USE", ""},
        {10, "IF_USESPECIAL", ""},
        {11, "IF_SINGLEAGE", "don't use age[1] even if it is active"},
        {12, "IF_SHOPDESTROY", ""},
        {13, "IF_UPDATE", ""},
        {14, "IF_ALWAYSEXP1", "expire even if not laying in the open and when non-active"},
        {15, "IF_ALWAYSEXP2", "expire ... when active"},
        {16, "IF_WP_SWORD", "is a weapon - sword"},
        {17, "IF_WP_DAGGER", "is a weapon - dagger"},
        {18, "IF_WP_AXE", "is a weapon - axe"},
        {19, "IF_WP_STAFF", "is a weapon - staff"},
        {20, "IF_WP_TWOHAND", "is a weapon - two-handed sword"},
        {21, "IF_USEDESTROY", "using it destroys the object"},
        {22, "IF_USEACTIVATE", "may be turned on (activated)"},
        {23, "IF_USEDEACTIVATE", "may be turned off (deactivated)"},
        {24, "IF_MAGIC", "is magical"},
        {25, "IF_MISC", "is neither weapon nor armor nor magical"},
        {26, "IF_REACTIVATE", "reactive item whenever it expires"},
        {27, "IF_PERMSPELL", "permanent spell (may take mana to keep up)"},
        {28, "IF_UNIQUE", "unique item"},
        {29, "IF_DONATE", "auto-donate this item"},
        {30, "IF_LABYDESTROY", "destroy when leaving labyrinth"},
        {31, "IF_NOMARKET", "dont change the price for this item"},
        {32, "IF_HIDDEN", "hard to see, uses data[9] for difficulty"},
        {33, "IF_STEPACTION", "special routine to call when stepped on"},
        {34, "IF_NODEPOT", "not storable in depot"},
        {35, "IF_LIGHTAGE", "ages faster when exposed to light"},
        {36, "IF_EXPIREPROC", "special procedure for expire"},
        {37, "IF_IDENTIFIED", "item has been identified"},
        {38, "IF_NOEXPIRE", "dont expire item"},
        {39, "IF_SOULSTONE", "item was enhanced by a soulstone"},
        {-1, nullptr, nullptr},
};

/* the generic names the "named" list leaves out (acct.c bad_names) */
const char *const label_generic_names[56] = {
        "Guard",
        "Janitor",
        "Peacekeeper",
        "Merchant",
        "Barkeeper",
        "Cityguard",
        "Librarian",
        "Amazon",
        "Swordsman",
        "Thief",
        "Adventurer",
        "Tower Guard",
        "Tower Ratling",
        "Tower Greenling",
        "Tower Skeleton",
        "Tower Seyan'Du",
        "Tower Warrior",
        "Tower Sorceress",
        "Golem",
        "Ghost",
        "Gatekeeper",
        "Skeleton",
        "Outlaw",
        "Manager",
        "Lizard Youngster",
        "Lizard Youth",
        "Lizard Worker",
        "Lizard Fighter",
        "Lizard Warrior",
        "Lizard Mage",
        "Bartender",
        "Spellcaster",
        "Spellcaster Guard",
        "Keeper",
        "Knight",
        "Undead",
        "Spider",
        "Robber",
        "Undead Lord",
        "Lord",
        "Flame",
        "Lizard Knight",
        "Lizard Archmage",
        "Undead King",
        "Spellcaster Lord",
        "Tower Arch-Templar",
        "Tower Arch-Harakim",
        "Lizard Defender",
        "Elite Lizard Guard",
        "Mage",
        "Archmage",
        "Swindler",
        "Sea Golem",
        "Barbaric Fighter",
        "Lizard Attacker",
        "Lizard Necromancer",
};

/* the item drivers: generated from core/itemdrivers.h at build time */
#include "driver_info.inc"
