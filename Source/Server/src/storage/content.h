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
 * The world's built content as text files: merc-server
 * dump-content / load-content, for review and diffs in git, and what a
 * new world is made from (merc-server init). The database stays what the
 * server runs on; these are a copy that can be edited and loaded back
 * (server stopped, through the storage).
 *
 * <dir>/ (default content/):
 *   char_templates/NNNN-<name>.toml   the kinds of characters, the players' classes and
 *                                     what the game calls up (used != 0)
 *   npcs/NNNN-<name>.toml             the placed NPCs: the kind, the place and
 *                                     the NPC's own values, everything else is
 *                                     the kind's (Common/placed_npc.h). In the
 *                                     world each is a template of its own that
 *                                     respawns; the numbers are shared
 *   item_templates/NNNN-<name>.toml
 *   items/NNNNNN-<name>.toml          the placed items: in use, not carried,
 *                                     on the map (doors, chests, torches,
 *                                     signs; also what players dropped):
 *                                     the template, the place and the
 *                                     item's own values, everything else is
 *                                     the template's (Common/placed_item.h)
 *   map/CC-RR.toml                    per 32x32 chunk: sprite, fsprite and
 *                                     flags (bits 0-31, the built-in ones;
 *                                     the effects' bits 32+ are not content)
 *   map/legend.toml                   which sprite each number in the chunks is
 *                                     (Common/sprite_ids.h); only the sprites
 *                                     the map has
 *   recipes/<book>.toml               the crafting recipes (game/world/recipes.h):
 *                                     potion, ring, polish, amulet (miss,
 *                                     font, mixes, refusals) and soulstone
 *                                     (equipment); rows are ordered by base
 *                                     and ingredient, names are comments
 *   areas.toml                        the map's named areas (game/world/area.h): one
 *                                     row per area, a rectangle and its name
 *   zones/NNNNN-<name>.toml           the weather zones (game/world/zones.h):
 *                                     name and effects (kind, strength in
 *                                     percent); the number is
 *                                     the zone painted on the map's zone layer
 *   quests/NNNN-<title>.toml          the quests (Common/quest_text.h): who gives one, its
 *                                     texts, objectives and rewards
 *   knowledge/NNNN-<name>.toml        what the NPCs answer (Common/knowledge_text.h), a file for
 *                                     each npc_know_area; beside them words.toml (words not read,
 *                                     words read as another), riddles.toml and switches.toml (the
 *                                     labyrinth's)
 * With it goes the folder of the sprites (Resources/Sprites, sprites_folder() in content_files.h): the world learns their
 * names from it, not their pictures. dump-content does not write it. A record's sprite is such a name, "" for none
 * (Common/sprite_ids.h).
 * A file's number is what counts; the name after it is for people. Every
 * field of a record is a key (TOML, toml.h); strings are written whole, so
 * the leftover bytes after the NUL show as \u0000... and survive.
 *
 * load-content takes the files as the content: a template without a file
 * is deleted (used = 0), a new file creates one; a
 * placed item without a file is removed (but what can be taken stays in a
 * running world: a player dropped it, and it expires), a new or moved one is
 * put on its tile; map chunks without a file have empty built layers, a recipe book
 * without a file has no rows, a zone or a quest
 * without a file is gone. Everything is
 * checked before anything changes. dump then load changes nothing.
 */
#ifndef OPENMERC_CONTENT_H
#define OPENMERC_CONTENT_H

#include <string>
#include <vector>

/* the commands (app/content_commands.cpp) do the rest: load-content makes
   the NPCs that changed anew, relights the map when it changed and says
   what changed */

struct DumpCounts {
    int char_templates, item_templates, items, chunks, recipe_files, zone_files, areas, quests, knowledge_files, tables;
};
/* open the world, write its content into dir (default content/; the .toml
   files already there go first), close it; 0, or 1 with the message on
   stderr */
int dump_content(const char *dir, DumpCounts &counts);

struct LoadCounts {
    int templates_changed, templates_deleted, chunks_changed, items_changed, items_removed, recipe_files_changed,
            zones_changed, areas_changed, quests_changed, knowledge_changed, tables_changed, sprites_changed;
    bool sprites_found;                       /* false: no folder of sprites, the world keeps those it knows */
    std::vector<int> npcs_changed, npcs_gone; /* the placed ones, by their numbers */
};
/* read and check every file in dir (default content/), then give the world, which is open, the files' content; false:
   the reason is in err and the world unchanged. running: a server runs on it */
bool load_content(const char *dir, bool running, LoadCounts &counts, std::string &err);

#endif
