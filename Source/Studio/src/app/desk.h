/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The desk: the project being edited with everything the panels, the keys and the mouse work on, and what each of them
   can ask for: another workspace, a message to the user, a save, a reload. The window round it is Studio (studio.h). */
#ifndef STUDIO_DESK_H
#define STUDIO_DESK_H

#include <string>
#include <vector>
#include "app/art_panel.h"
#include "app/context_menu.h"
#include "app/kind_family.h"
#include "app/map_tools.h"
#include "app/npc_wizard.h"
#include "app/panels.h"
#include "app/pentagram_panel.h"
#include "app/player_panel.h"
#include "app/pole_panel.h"
#include "app/portal_panel.h"
#include "app/project.h"
#include "app/knowledge_panel.h"
#include "app/quest_panel.h"
#include "app/recipe_panel.h"
#include "app/shrine_panel.h"
#include "app/workspace.h"
#include "edit/editor.h"
#include "gfx/sprite_store.h"
#include "view/map_view.h"
#include "view/overview.h"
#include "world/map_check.h"
#include "world/sprite_shelf.h"

/* What is selected, armed, open or half typed in. All of it points into the map by index, so a reload starts it over
   as a whole: a new panel's state belongs here. */
struct Picks {
    ItemUi items;
    NpcUi npcs;
    SelectUi selection;
    AreaUi areas;
    ZoneUi zones;
    QuestUi quests;
    KnowledgeUi dialogue;
    RecipeUi recipes;
    PortalUi portals;
    KindUi spawners, loot;
    PentagramUi pentagrams;
    PoleUi poles;
    ShrineUi shrines;
    ItemWizard item_wizard;
    NpcWizard npc_wizard;
    MapMenu menu;                 /* what the right-click menu was opened on */
    std::vector<MapIssue> issues; /* what "Check the map" found */
};

class Desk {
  public:
    /* `renderer` may be null: then nothing has a picture (a test) */
    Desk(Project &project, SDL_Window *window, SDL_Renderer *renderer);
    ~Desk();
    Desk(const Desk &) = delete;
    Desk &operator=(const Desk &) = delete;

    Project &project;
    MapData &map; /* the project's */
    SDL_Window *window;
    SDL_Renderer *renderer;
    SpriteStore store;
    Overview overview;
    MapView view;
    Editor editor;
    PanelState panels;
    ToolIcons icons;
    ArtUi art;
    SpriteChooser chooser;
    ServerTool server; /* the server's own commands ... */
    PlayerUi players;  /* ... and its players: not part of the map, a reload leaves them alone */
    Picks picks;
    MapTools tools;

    Workspace workspace = Workspace::Terrain;   /* changed by enter() */
    WorldLayer world_layer = WorldLayer::Floor; /* what the Terrain Builder works on: changed by set_world_layer() */
    bool zone_tint = true, area_label = true;   /* the overlays only their own workspace shows */
    uint32_t flags_shown = 0;                   /* the flags tinted in the Flags workspace */
    int home_x = MAP_SIZE / 2, home_y = MAP_SIZE / 2; /* the middle of the town */

    /* the line at the bottom of the window, for six seconds and `longer` */
    std::string message;
    double message_until = 0;
    void say(const std::string &text, double longer = 0);
    /* what is worth knowing at the start: a server that runs on this content, what is odd about the folder */
    void greet();

    /* another workspace: its tools, brush layer and selection layers (the view toggles are shared) */
    void enter(Workspace to);
    void set_world_layer(WorldLayer layer);
    /* the Terrain Builder's pencil with this sprite */
    void paint_with(WorldLayer layer, int sprite);

    bool save();
    /* saves, and has the server bring the saved files into its world (the running one, or its database when none runs) */
    void push();
    bool pushing() const
    {
        return push_under_way;
    }
    /* each frame: what the server has answered */
    void server_answers();
    /* Each frame, before anything is drawn: takes in the art that is new or another, whoever changed it. Another program
       (Sprite Studio, a paint program) is looked for once a second, and for a picture it painted over in its file when
       somebody comes back to this window. */
    void follow_art();
    std::function<bool(const char *url)> open_url = SDL_OpenURL; /* a test's is another */
    double look_again = 0;                                       /* when that is, by the clock of the message */
    bool every_file = false;                                     /* the next look goes over each file */
    /* reads the content again; everything not saved is gone */
    bool reload(); /* false: it says why, and nothing has changed */
    /* puts the last save's files back from the backup and reads them */
    void restore();

    /* what the forms ask for: a message, the camera on the selected item or NPC */
    void answer_item(const ItemPanelResult &r);
    void answer_npc(const ItemPanelResult &r);
    /* the camera on the area's middle */
    void show_area(int index);

    /* what the Art workspace works with */
    ArtEnv art_env();

  private:
    bool push_under_way = false;
    bool was_here = true; /* the window had the keyboard */

    void pushed(const ServerAnswer &a);
    Picks fresh_picks();
    void take_pictures();
    bool another_program_changed_art();
    /* the asset's sprite gets the name somebody typed, in the content's files too */
    bool rename_art(const Art &a, const std::string &typed, std::string &err);
    /* the lists of sprites by what the map uses them for, the names, the overview */
    void read_map();
};

#endif
