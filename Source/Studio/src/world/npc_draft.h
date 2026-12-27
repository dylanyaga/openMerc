/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The "add a new NPC" wizard's model, without a window: the roles it knows, which existing kinds a new one can
   start from, the draft, and how strong it is made. The strength is a level: the mean of the five attributes. */
#ifndef STUDIO_NPC_DRAFT_H
#define STUDIO_NPC_DRAFT_H

#include <string>
#include <vector>
#include "world/art_library.h"
#include "world/item_types.h"
#include "world/map_data.h"

constexpr int MAX_NPC_LEVEL = 250;

struct NpcRole {
    const char *name;
    const char *what;
    bool (*matches)(const Npc &n);
    std::vector<TypeField> fields; /* what it does: the record fields the behaviour step shows */
};

/* every role, in the order the list shows them */
const std::vector<NpcRole> &npc_roles();
/* for each role the kinds (indices into map.npcs) a new one can start from, one for each different name,
   picture and level, by number */
std::vector<std::vector<int>> npc_role_bases(const MapData &map);
/* a new character's fields, taken from `base` without its place, what it has lived through and whether it
   respawns (a template) */
TomlTable npc_draft(const MapData &map, int base);
/* the name, the name in running text ("the ..." stays) and the description */
void set_npc_text(TomlTable &fields, const std::string &name, const std::string &description);
/* the mean of the five attributes, at least 1 */
int npc_level(const TomlTable &fields);
/* `fields` with attributes, pools, the skills it has, weapon and armor bonus and experience scaled from its own
   level to `level`; unchanged at its own level */
TomlTable scale_npc(const TomlTable &fields, int level);
/* The kind (index into map.npcs) an NPC like the draft can be placed from, with what differs as its own values; the one
   that needs the fewest of them. -1: it takes a new kind. */
int npc_kind_for_draft(const MapData &map, const TomlTable &fields);
/* what is missing or wrong, in words (empty: it can be made) */
std::vector<std::string> npc_problems(const NpcRole &role, const TomlTable &fields, const ArtLibrary &art);

#endif
