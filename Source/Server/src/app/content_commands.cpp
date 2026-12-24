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
 * merc-server dump-content / load-content (content_commands.h).
 */
#include <cstdio>

#include "core/server.h"
#include "storage/content.h"
#include "storage/storage.h"
#include "app/content_commands.h"
#include "game/world/populator.h"

int cmd_dump_content(const char *dir)
{
    DumpCounts n;

    if (dump_content(dir, n)) {
        return 1;
    }
    printf("Wrote %d character templates, %d item templates, %d placed items, %d map chunks, %d recipe files, %d "
           "zones, %d areas, %d quests, %d knowledge files and %d files of tables "
           "to %s.\n",
           n.char_templates, n.item_templates, n.items, n.chunks, n.recipe_files, n.zone_files, n.areas, n.quests,
           n.knowledge_files, n.tables, dir ? dir : "content");
    return 0;
}

int cmd_load_content(const char *dir)
{
    LoadCounts n;

    if (load_content(dir, n)) {
        return 1;
    }
    if (n.items_changed || n.items_removed || n.chunks_changed) {
        game().populator.init_lights(); /* item lights and indoor daylight from the new state */
        printf("\n");
    }
    if (!storage().close()) {
        return 1;
    }
    printf("Loaded %s: %d templates changed or added, %d deleted; %d map chunks changed; %d placed items changed or "
           "added, %d removed; %d recipe files changed; %d zones changed; %d areas changed; %d quests "
           "changed; %d knowledge files changed; %d files of tables changed.\n",
           dir ? dir : "content", n.templates_changed, n.templates_deleted, n.chunks_changed, n.items_changed,
           n.items_removed, n.recipe_files_changed, n.zones_changed, n.areas_changed, n.quests_changed,
           n.knowledge_changed, n.tables_changed);
    return 0;
}
