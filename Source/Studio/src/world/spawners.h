/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The spawner family as a model without a window: what each item driver that calls up creatures keeps in its data
   slots (named, typed), which character templates it spawns and where they appear, and what is wrong with it. */
#ifndef STUDIO_SPAWNERS_H
#define STUDIO_SPAWNERS_H

#include <string>
#include <utility>
#include <vector>
#include "world/item_family.h"
#include "world/map_data.h"

enum class SlotKind {
    CharTemplate, /* a character template number */
    ItemTemplate, /* an item template number, 0 = none */
    Group,        /* an NPC group number (data slot 42 of the characters) */
    Count,
    Kind,    /* which one (a green ball's kind picks the greenling) */
    Guards,  /* how many guards a nest keeps, 1-3; 0 = 3 */
    Seconds, /* a nest's average time until a missing guard is made anew; 0 = the built-in pace */
    Runtime  /* the server keeps it while it runs: shown, never edited */
};

struct SpawnSlot {
    int slot;
    const char *label;
    SlotKind kind;
};

enum class Appears {
    AtTemplate, /* at the character template's own place (the respawn timer's) */
    NextToItem  /* on the free tile nearest the spawner */
};

struct SpawnerKind {
    int driver;
    const char *name;
    const char *what;
    Appears appears;
    const SpawnSlot *slots;
    int slot_count;
    int position_slot; /* first of the slots that hold mine wall positions (to slot 9), -1 = none */
    int choices;       /* the server picks what appears by itself unless these choice slots (this many) name
                          templates; 0 = the kind has no choice slots */
};

/* the first of the slots that name the templates a kind with `choices` picks from (the server's IDD_CHOICE1ST) */
inline constexpr int CHOICE_FIRST_SLOT = 4;

/* every kind, in the order the list shows them */
const SpawnerKind *spawner_kinds(int &count);
const SpawnerKind *spawner_kind(int driver);

/* a tile as the server keeps it in one number: x + y * MAP_SIZE */
int encode_position(int x, int y);
std::pair<int, int> decode_position(int stored);

/* the templates named in the choice slots (empty: the built-in ones, or a kind without them) */
std::vector<int> chosen_templates(const TomlTable &item);
void set_chosen_templates(TomlTable &item, const std::vector<int> &numbers);
/* the character template numbers the spawner calls up (it picks one of them at random when there are several) */
std::vector<int> spawned_templates(const TomlTable &item);
/* the mine wall tiles a skull needs standing, from its position slots (up to the first 0) */
std::vector<std::pair<int, int>> mine_wall_tiles(const TomlTable &item);
/* whether a fast mine wall item stands on the tile (the saved content may hold a wall that was mined away) */
bool mine_wall_stands(const MapData &map, int x, int y);
/* the character template with this number, or nullptr */
const Npc *char_template(const MapData &map, int number);
/* the number of the group the character template belongs to (data slot 42) */
int template_group(const Npc &n);
/* where the creature appears, when that is a place of its own (the template's place; false: next to the spawner) */
bool spawn_place(const MapData &map, const TomlTable &item, int &x, int &y);
/* what is wrong, in words (empty: nothing) */
std::vector<std::string> spawner_problems(const MapData &map, const TomlTable &item);

#endif
