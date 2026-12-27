/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Small tables of the game that are content (content/tables/): what creatures and stone piles may hold, what a crystal's
   creatures wear, the rare weapons, the special armour of treasure chests, the parts of the Labyrinth and what a soulstone does. Their files are read and written here, for the server
   and whoever edits them. */
#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Common/toml.h"

/* what a creature worth more than so much experience may carry besides its gear: four times in five one of the common
   things, else one of the rare ones */
struct Treasure {
    int more_than = 0;
    std::vector<int> common, rare; /* item templates: a number that stands there twice is twice as likely */

    bool operator==(const Treasure &) const = default;
};

/* what a crystal's creature may carry: once in so many, when its base is over a number, one of the items */
struct CrystalFind {
    int once_in = 1;
    int base_over = 0;
    std::vector<int> items;

    bool operator==(const CrystalFind &) const = default;
};

/* the armour a crystal's creature wears: the first row whose number its agility and its strength both reach */
constexpr int ARMOR_PIECES = 6; /* head, body, arms, legs, feet, cloak */

struct ArmorTier {
    int agility_and_strength = 0;
    int piece[ARMOR_PIECES] = {};

    bool operator==(const ArmorTier &) const = default;
};

/* the weapon it wields: the first row whose skill, agility and strength it reaches */
struct WeaponTier {
    int skill = 0; /* SK_* */
    int least_skill = 0, agility = 0, strength = 0;
    int weapon = 0;

    bool operator==(const WeaponTier &) const = default;
};

/* a plain weapon and its rare versions, one of each god's set */
constexpr int RARE_SETS = 4; /* Gorn's, Kwai's, the Purple One's, Skua's */

struct RareWeapon {
    int plain = 0;
    int rare[RARE_SETS] = {};

    bool operator==(const RareWeapon &) const = default;
};

/* armour a treasure chest gives as a special piece (Godly, of the Lion, ...), and the look it has then */
struct SpecialArmor {
    int item = 0;
    std::string sprite;

    bool operator==(const SpecialArmor &) const = default;
};

/* a part of the Labyrinth: where it begins, and who guards the way out (a character template; 0: nobody) */
struct LabyrinthPart {
    int x = 0, y = 0;
    int keeper = 0;

    bool operator==(const LabyrinthPart &) const = default;
};

/* what a soulstone makes of another thing: both are used up; what it makes gives this much more */
struct SoulstoneChange {
    int held = 0, made = 0;
    int hitpoints = 0, mana = 0;

    bool operator==(const SoulstoneChange &) const = default;
};

struct GameTables {
    std::vector<Treasure> treasures;           /* the best first: the first row that fits counts */
    std::vector<std::vector<int>> stone_piles; /* what a stone pile of each level hides */
    std::vector<CrystalFind> crystal_finds;
    std::vector<ArmorTier> armor;
    std::vector<WeaponTier> weapons;
    std::vector<RareWeapon> rare_weapons;
    std::vector<SpecialArmor> special_armor;
    std::vector<LabyrinthPart> labyrinth;
    std::vector<SoulstoneChange> soulstone_changes;
    std::vector<int> soulstone_skills; /* SK_*: what its power in a weapon or armour can raise, each as likely */

    bool operator==(const GameTables &) const = default;
};

/* which templates and sprites there are, and the templates' names for the comments (none: any will do, no comments) */
struct TableNames {
    std::function<bool(int)> item, npc;
    std::function<std::string(int)> item_name, npc_name;
    std::function<bool(const std::string &)> sprite;
};

/* every file's text, by its name without ".toml" */
std::map<std::string, std::string> table_files(const GameTables &tables, const TableNames &names);
/* what one file says, into `tables`; false with the reason in `err` */
bool read_table_file(const std::string &name, const TomlTable &t, const TableNames &names, GameTables &tables,
                     std::string &err);
