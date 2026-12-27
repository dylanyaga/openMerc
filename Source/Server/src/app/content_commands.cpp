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
#include <string>

#include "core/server.h"
#include "storage/content.h"
#include "storage/storage.h"
#include "app/content_commands.h"
#include "app/game.h"
#include "game/npc/lab9.h"
#include "game/quests/quests.h"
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

int bring_in_content(const char *dir, WorldIs world, std::string &msg)
{
    const bool running = world == WorldIs::running;
    LoadCounts n;
    char text[700];

    if (!load_content(dir, running, n, msg)) {
        return 1;
    }
    if (world != WorldIs::refilled) {
        for (const int nr : n.npcs_gone) {
            game().populator.remove_char(CharTemplate(nr));
        }
        for (const int nr : n.npcs_changed) {
            game().populator.reset_char(CharTemplate(nr));
        }
    }
    if (n.items_changed || n.items_removed || n.chunks_changed) {
        game().visibility.forget(); /* walls and doors: nobody knows any more what is seen from where */
        game().pathfinder.init();
        game().populator.init_lights(!running); /* item lights and indoor daylight from the new state */
    }
    if (n.zones_changed) {
        game().weather.told_anew();
    }
    if (running) { /* what a start does with the content */
        if (n.knowledge_changed) {
            game().riddles.forget_guessers();
        }
        if (n.knowledge_changed || n.items_changed) {
            game().riddles.init();
        }
        if (n.quests_changed || n.templates_changed) { /* (a line of the log shows the picture of what to bring) */
            game().quests->edition++;
        }
        storage().save_soon();
    }
    snprintf(text, sizeof(text),
             "Loaded %s: %d templates changed or added, %d deleted; %d map chunks changed; %d placed items changed or "
             "added, %d removed; %d recipe files changed; %d zones changed; %d areas changed; %d quests "
             "changed; %d knowledge files changed; %d files of tables changed; %d sprites changed.%s",
             dir && *dir ? dir : "content", n.templates_changed, n.templates_deleted, n.chunks_changed, n.items_changed,
             n.items_removed, n.recipe_files_changed, n.zones_changed, n.areas_changed, n.quests_changed,
             n.knowledge_changed, n.tables_changed, n.sprites_changed,
             n.sprites_found ? "" : " (No folder of sprites was found: see sprites in server.conf.)");
    msg = text;
    return 0;
}
