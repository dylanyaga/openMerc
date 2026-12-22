/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* openMerc Studio: the game's editor. This step: the whole map, loaded and scrollable. */
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <string>
#include "app/colours.h"
#include "imgui.h"
#include "imgui_internal.h" // closing the top popup on Escape (no public call)
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "app/item_panel.h"
#include "app/npc_wizard.h"
#include "app/studio_settings.h"
#include "app/art_panel.h"
#include "app/context_menu.h"
#include "world/art_library.h"
#include "app/goto_panel.h"
#include "world/map_check.h"
#include "app/panels.h"
#include "app/pentagram_panel.h"
#include "app/portal_panel.h"
#include "app/loot_panel.h"
#include "app/pole_panel.h"
#include "app/shrine_panel.h"
#include "world/poles.h"
#include "world/shrines.h"
#include "app/spawner_panel.h"
#include "app/sprite_label.h"
#include "app/recipe_panel.h"
#include "app/workspace.h"
#include "view/minimap.h"
#include "edit/editor.h"
#include "edit/save_plan.h"
#include "world/content_check.h"
#include "gfx/sprite_store.h"
#include "world/chunk_writer.h"
#include "view/map_view.h"
#include "world/area_names.h"
#include "world/sprite_kinds.h"
#include "world/map_flags.h"

namespace {

struct Options {
    std::string content, gfx;
    std::string screenshot; /* --screenshot FILE: draw a few frames, save the window, quit */
    int at_x = -1, at_y = -1;
    double zoom = 1;
    bool overlay = false, zones = false, grid = false, areas = false, hide_walls = false, light = false,
         transparent = false;
    unsigned flag_mask = 0;         /* --flags N: the map flag bits shown (--overlay: MOVEBLOCK) */
    int click_x = -1, click_y = -1; /* --demo-click X,Y: a click on that tile, for pictures and checks */
    int zone = 0;
    bool click_right = false; /* --demo-right: the demo click is a right click */
    int brush_sprite = -1, brush_size = 1, area = -1;
    std::string workspace;   /* --workspace NAME: the workspace to start in */
    std::string tool, layer; /* --tool pencil|rect --layer flags|floor|object: for pictures */
};

void usage()
{
    fprintf(stderr, "usage: openmerc-studio [--content DIR] [--gfx DIR] [--at X,Y] [--zoom Z]\n"
                    "                       [--screenshot FILE.png]\n"
                    "  --content DIR  the server's content folder (default: Server/content of this checkout)\n"
                    "  --gfx DIR      the sprites, NNNNN.png (default: Resources/Graphics)\n");
}

bool parse(int argc, char **argv, Options &o)
{
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        const bool more = i + 1 < argc;

        if (a == "--content" && more) {
            o.content = argv[++i];
        } else if (a == "--gfx" && more) {
            o.gfx = argv[++i];
        } else if (a == "--screenshot" && more) {
            o.screenshot = argv[++i];
        } else if (a == "--at" && more) {
            if (sscanf(argv[++i], "%d,%d", &o.at_x, &o.at_y) != 2) {
                return false;
            }
        } else if (a == "--zoom" && more) {
            o.zoom = atof(argv[++i]);
        } else if (a == "--demo-right") {
            o.click_right = true;
        } else if (a == "--demo-click" && more) {
            if (sscanf(argv[++i], "%d,%d", &o.click_x, &o.click_y) != 2) {
                return false;
            }
        } else if (a == "--sprite" && more) {
            o.brush_sprite = atoi(argv[++i]);
        } else if (a == "--size" && more) {
            o.brush_size = atoi(argv[++i]);
        } else if (a == "--workspace" && more) {
            o.workspace = argv[++i];
        } else if (a == "--tool" && more) {
            o.tool = argv[++i];
        } else if (a == "--layer" && more) {
            o.layer = argv[++i];
        } else if (a == "--overlay") {
            o.overlay = true;
        } else if (a == "--area" && i + 1 < argc) { /* chooses area N (for pictures) */
            o.area = atoi(argv[++i]);
        } else if (a == "--zone" && more) { /* the zone the brush holds (for pictures) */
            o.zone = atoi(argv[++i]);
        } else if (a == "--zones") {
            o.zones = true;
        } else if (a == "--flags" && more) {
            o.flag_mask = (unsigned)strtoul(argv[++i], nullptr, 0);
        } else if (a == "--areas") {
            o.areas = true;
        } else if (a == "--light") {
            o.light = true;
        } else if (a == "--transparent") {
            o.transparent = true;
        } else if (a == "--hide-walls") {
            o.hide_walls = true;
        } else if (a == "--grid") {
            o.grid = true;
        } else {
            return false;
        }
    }
    return true;
}

/* the first of the folders that exists: next to the program (build/linux/ in Source/Studio), or the cwd */
std::string find_folder(const char *relative_to_program, const char *relative_to_cwd)
{
    namespace fs = std::filesystem;
    const char *base = SDL_GetBasePath();
    const std::string candidates[] = {std::string(base ? base : "") + relative_to_program, relative_to_cwd};

    for (const std::string &c : candidates) {
        std::error_code ec;

        if (fs::is_directory(c, ec)) {
            return fs::weakly_canonical(c, ec).string();
        }
    }
    return candidates[0];
}

/* the middle of the town: the zone named Aston if there is one, else the map's middle */
void home_tile(const MapData &map, int &hx, int &hy)
{
    long long sx = 0, sy = 0, n = 0;
    int aston = 0;

    for (const auto &z : map.zones) {
        if (z.second.name.find("Aston") != std::string::npos) {
            aston = z.first;
        }
    }
    for (int y = 0; aston && y < MAP_SIZE; y++) {
        for (int x = 0; x < MAP_SIZE; x++) {
            if (map.at(x, y).zone == aston) {
                sx += x;
                sy += y;
                n++;
            }
        }
    }
    hx = n ? (int)(sx / n) : MAP_SIZE / 2;
    hy = n ? (int)(sy / n) : MAP_SIZE / 2;
}

} // namespace

int main(int argc, char **argv)
{
    Options opt;

    if (!parse(argc, argv, opt)) {
        usage();
        return 2;
    }
    if (opt.content.empty()) {
        opt.content = find_folder("../../../Server/content", "../Server/content");
    }
    if (opt.gfx.empty()) {
        opt.gfx = find_folder("../../../../Resources/Graphics", "../../Resources/Graphics");
    }

    MapData map;
    SpriteFiles files;
    std::string err;

    if (!files.scan(opt.gfx, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    ArtLibrary art; /* the art added with Studio: its numbers are not given out again */

    if (!art.load(opt.gfx, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    for (const Art &a : art.entries) {
        files.hold(a.first, a.count);
    }
    const ContentCheck folder = check_content_folder(opt.content);

    for (const std::string &w : folder.warnings) {
        fprintf(stderr, "warning: %s\n", w.c_str());
    }
    if (!folder.errors.empty()) {
        for (const std::string &e : folder.errors) {
            fprintf(stderr, "%s\n", e.c_str());
        }
        return 1;
    }
    printf("loading %s ...\n", opt.content.c_str());
    if (!map.load(opt.content, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    printf("%d map chunks, %zu placed items, %zu zones in %.2f s; %d sprite files\n", map.chunk_files, map.items.size(),
           map.zones.size(), map.load_seconds, files.count());

    /* before SDL_Init: the app id the desktop matches to openmerc-studio.desktop (its name and icon) */
    SDL_SetAppMetadata("openMerc Studio", "0.1", "openmerc-studio");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    /* hidden until the renderer exists: making it rebuilds the window, and GNOME's dock drops the icon of a
       launcher's app whose window is rebuilt on screen */
    SDL_Window *window = SDL_CreateWindow("openMerc Studio", 1600, 900,
                                          SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;

    if (!renderer) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_ShowWindow(window);
    /* the window icon: the copy the Makefile puts beside the program */
    const char *program_dir = SDL_GetBasePath();
    SDL_Surface *icon = program_dir ? SDL_LoadPNG((std::string(program_dir) + "openmerc-studio.png").c_str()) : nullptr;
    if (icon) {
        SDL_SetWindowIcon(window, icon);
        SDL_DestroySurface(icon);
    }

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    {
        SpriteStore store(renderer, files);
        Overview overview;
        MapView view(map, store, overview);
        Editor editor(map);
        PanelState panels;
        ItemUi item_ui;
        ItemWizard item_wizard_ui;
        NpcWizard npc_wizard_ui;
        PortalUi portal_ui;
        SpawnerUi spawner_ui;
        LootUi loot_ui;
        PoleUi pole_ui;
        ShrineUi shrine_ui;
        ToolIcons icons;
        NpcUi npc_ui;
        SelectUi sel_ui;
        WorldLayer world_layer = WorldLayer::Floor; /* what the World workspace works on */
        WorldLayer world_layer_seen = world_layer;
        panels.selection = &sel_ui.sel;
        AreaUi area_ui;
        ZoneUi zone_ui;
        GotoUi goto_ui;
        std::vector<MapIssue> issues; /* what "Check the map" found */
        bool issues_open = false;
        bool show_minimap = true;
        bool show_import = false;  /* File > Import sprites */
        double minimap_zoom = 1;   /* 1, 2, 4 or 8 */
        bool minimap_iso = false;  /* the minimap as the main view draws it, not as the map is stored */
        bool unsaved_open = false; /* the list of what a save would write */
        RecipeUi recipe_ui;
        /* the item form's sprite chooser: it can import a PNG as a new sprite, which then shows up everywhere */
        auto sprite_choice = [&]() {
            return SpriteChoice{&store,
                                &panels.item_sprites,
                                &files,
                                window,
                                [&](int nr) {
                                    const Art *has = art.at(nr);

                                    /* a character's pictures are not offered for items or tiles */
                                    if (has && has->kind == ArtKind::Character) {
                                        store.forget(nr);
                                        return;
                                    }
                                    /* a new picture goes into the art library, unless it is part of an asset */
                                    if (nr >= FIRST_NEW_SPRITE && !art.at(nr)) {
                                        std::string why;

                                        art.entries.push_back({"Imported", ArtKind::Object, nr, 1, 0});
                                        files.hold(nr, 1);
                                        if (!art.save(opt.gfx, why)) {
                                            fprintf(stderr, "%s\n", why.c_str());
                                        }
                                    }
                                    store.forget(nr);
                                    overview.forget_sprite(nr);
                                    for (std::vector<int> *list :
                                         {&panels.item_sprites, &panels.all, &panels.everything, &panels.spare}) {
                                        list->insert(std::lower_bound(list->begin(), list->end(), nr), nr);
                                    }
                                },
                                &panels.everything,
                                renderer};
        };
        item_ui.choice = sprite_choice();
        MapMenu context; /* what the right-click menu was opened on */
        struct {
            bool on = false;
            int ax = 0, ay = 0; /* the tile that was grabbed */
            Selection sel;      /* what moves with it */
        } tile_drag;
        int area_grab_x = 0, area_grab_y = 0; /* the tile the cursor was on when an area's handle was grabbed */
        int drag_grab_x = 0, drag_grab_y = 0; /* ... and when an item or NPC was grabbed */
        int drag_item = -1;                   /* the item being dragged */
        int drag_npc = -1;                    /* the NPC being dragged */
        int tip_x = -1, tip_y = -1;           /* the tile the tooltip is for, and since when the cursor stays on it */
        double tip_since = 0;
        struct {
            bool making = false;
            int x = 0, y = 0; /* where the new area's rectangle was started */
        } area_draw;
        const float rail_w = 68; /* the workspace rail */
        /* the side panels' widths: dragged at their inner edges, kept between runs (pictures and demo clicks always
           start from the defaults and never write the file) */
        const bool keep_settings = opt.screenshot.empty() && opt.click_x < 0;
        std::string settings_file;
        if (keep_settings) {
            if (char *pref = SDL_GetPrefPath("openMerc", "Studio")) {
                settings_file = std::string(pref) + "settings.toml";
                SDL_free(pref);
            }
        }
        const StudioSettings saved_settings = keep_settings ? load_settings(settings_file) : StudioSettings{};
        StudioSettings last_saved = saved_settings;
        float left_w = saved_settings.left_panel, right_w = saved_settings.right_panel;
        const float MIN_MAP = 320; /* the map keeps at least this much between the panels */
        /* the rectangle tool: the selection, a drag that makes or moves it, the clipboard */
        struct {
            bool has = false, making = false, moving = false, pasting = false;
            int x0 = 0, y0 = 0, x1 = 0, y1 = 0; /* the selection (corners in any order) */
            int ax = 0, ay = 0;                 /* where the drag started */
            Clip clip;
            Selection base; /* the selection when the drag began: Shift and Ctrl work on it, not on each frame's */
        } region;
        const auto modifier_mode = [](const ImGuiIO &k) {
            return k.KeyShift ? SelectMode::Add : k.KeyCtrl ? SelectMode::Remove : SelectMode::Replace;
        };
        int home_x, home_y;

        const std::string icons_dir = find_folder("../../icons", "icons");
        icons.load(renderer, icons_dir);
        overview.start(map, files);
        sprite_usage(map, panels.floors, panels.fsprites);
        SpriteKinds kinds;

        kinds.build(map, &art);
        sprite_names().build(map);
        panels.all = kinds.used(files.all());
        panels.item_sprites = kinds.usable(files.all());
        panels.spare = kinds.spare(files.all());
        panels.everything = kinds.not_character(files.all());
        home_tile(map, home_x, home_y);
        npc_wizard_ui.library = &art;
        panels.art = &art;
        ArtUi art_ui;
        /* what the Art workspace works with: the ground and the character its preview shows come from the game */
        auto art_env = [&]() {
            ArtEnv env;

            env.wizard = {&files, &art, opt.gfx, window, renderer, {}};
            env.wizard.scene.ground = store.get(map.at(home_x, home_y).sprite);
            for (const Npc &n : map.npcs) {
                if (n.sprite && files.has_file(n.sprite + 8)) { /* standing, facing down */
                    env.wizard.scene.person = store.get(n.sprite + 8);
                    break;
                }
            }
            env.store = &store;
            env.map = &map;
            env.unsaved = editor.dirty();
            env.added = sprite_choice().imported;
            env.removed = [&](int nr) {
                store.forget(nr);
                overview.forget_sprite(nr);
                for (std::vector<int> *list : {&panels.item_sprites, &panels.all, &panels.everything, &panels.spare}) {
                    list->erase(std::remove(list->begin(), list->end(), nr), list->end());
                }
            };
            return env;
        };
        view.selected_tiles = &sel_ui.sel.tiles;
        area_ui.selected = opt.area;
        /* the workspace: --workspace, else the one the picture options belong to */
        Workspace workspace = Workspace::Terrain;

        if (!opt.workspace.empty()) {
            if (!workspace_named(opt.workspace, workspace)) {
                fprintf(stderr, "no workspace named %s\n", opt.workspace.c_str());
                return 2;
            }
        } else if (opt.area >= 0 || opt.areas) {
            workspace = Workspace::Areas;
        } else if (opt.layer == "flags" || opt.overlay || opt.flag_mask) {
            workspace = Workspace::Flags;
        } else if (opt.zones) {
            workspace = Workspace::Zones;
        } else if (opt.tool == "item") {
            workspace = Workspace::Items;
        }
        view.options = workspace_info(workspace).view; /* one set of view toggles for every workspace */
        bool zone_tint = true, area_label = true;      /* the overlays that only their own workspace shows */
        view.options.grid = opt.grid;
        view.options.hide_walls = opt.hide_walls;
        view.options.light_radius = opt.light;
        view.options.transparent_walls |= opt.transparent;
        sel_ui.mask = workspace_info(workspace).mask;
        /* the family of placed items the workspace edits: its lists, clicks, hover and rectangles skip the others */
        auto use_family = [&](Workspace w) {
            const ItemFamily fam = workspace_info(w).family;
            const int only = workspace_edits_items(w) ? (int)fam : -1;

            item_ui.family = fam;
            sel_ui.mask.item_family = only;
            view.item_family = only;
            if (item_ui.selected >= 0 && only >= 0 && family_of(map.items[(size_t)item_ui.selected].table) != fam) {
                item_ui.selected = -1;
            }
            if (item_ui.armed >= 0 && only >= 0 && family_of(map.item_templates[(size_t)item_ui.armed].table) != fam) {
                item_ui.armed = -1;
            }
        };

        use_family(workspace);
        editor.brush.tool = workspace_tool(workspace, editor.brush.tool);
        uint32_t user_mask =
                opt.flag_mask |
                (opt.overlay ? 1u : 0); /* the flags the user shows; painting flags shows its flag on top */

        view.camera.zoom = opt.zoom;
        view.centre_on(opt.at_x >= 0 ? opt.at_x : home_x, opt.at_y >= 0 ? opt.at_y : home_y);
        if (!opt.tool.empty()) { /* --tool and --layer: for pictures */
            editor.brush.tool = opt.tool == "pencil" ? Tool::Pencil : opt.tool == "item" ? Tool::Item : Tool::Rect;
            editor.brush.zone = opt.zone;
            editor.brush.layer = opt.layer == "floor" || opt.layer == "background" ? Layer::Floor
                                 : opt.layer == "foreground" || opt.layer == "fsprite" || opt.layer == "object"
                                         ? Layer::Fsprite
                                         : Layer::Flags;
            editor.brush.tool = workspace_tool(workspace, editor.brush.tool);
            world_layer = editor.brush.layer == Layer::Fsprite ? WorldLayer::Fsprite : WorldLayer::Floor;
            world_layer_seen = world_layer;
            if (opt.brush_sprite >= 0) {
                editor.brush.sprite = opt.brush_sprite;
            }
            editor.brush.size = opt.brush_size;
        }

        enum class Pending {
            None,
            Quit,
            Reload,
            Restore
        };
        Pending pending = Pending::None;
        bool open_question = false; /* opened where the popup is, not inside a menu's ID scope */
        bool running = true, was_dirty = false;
        const float io_width = 1600, io_height = 900; /* the window's size, for the demo click */
        int demo = 0;                                 /* frames since the overview was done */
        int frame = 0, rect_x = -1, rect_y = -1;
        Uint64 last = SDL_GetTicksNS();
        double fps = 0, message_until = 0;
        std::string message;
        auto apply_world_mask = [&]() { /* what a selection takes in the Terrain Builder follows its tab */
                                        sel_ui.mask.tiles = true;
                                        sel_ui.mask.items = sel_ui.mask.npcs = false;
                                        sel_ui.mask.parts =
                                                world_layer == WorldLayer::Floor ? PART_FLOOR : PART_FSPRITE;
        };
        if (workspace == Workspace::Terrain) {
            apply_world_mask();
        }
        /* another workspace: its tools, brush layer and selection layers (the view toggles are shared) */
        auto enter = [&](Workspace to) {
            const bool keep_tiles = workspace_works_on_tiles(workspace) && workspace_works_on_tiles(to);

            workspace = to;
            editor.brush.tool = workspace_tool(to, editor.brush.tool);
            if ((to == Workspace::Poles || to == Workspace::Shrines) && editor.brush.tool == Tool::Item) {
                editor.brush.tool = Tool::Select; /* a new pole or shrine is started on purpose */
            }
            editor.brush.layer = workspace_layer(to, editor.brush.layer);
            sel_ui.mask = workspace_info(to).mask;
            use_family(to);
            if (to == Workspace::Terrain) {
                apply_world_mask();
            }
            if (!keep_tiles) {
                sel_ui.sel.clear();
            } else if (to != Workspace::Move) { /* only Move works on items and NPCs together with tiles */
                sel_ui.sel.items.clear();
                sel_ui.sel.npcs.clear();
            }
            region = {};
            if (!workspace_edits_items(to)) {
                item_ui.armed = -1;
            }
            if (to != Workspace::Npcs) {
                npc_ui.armed = -1;
            }
        };
        auto say = [&](const std::string &text) {
            message = text;
            message_until = (double)SDL_GetTicks() / 1000 + 6;
        };
        auto save = [&]() {
            int written = 0;

            if (editor.save(opt.content, err, written)) {
                const std::string server_running = server_warning(running_servers());

                say("saved " + std::to_string(written) + " files" +
                    (server_running.empty() ? "" : "; " + server_running));
                if (!server_running.empty()) {
                    message_until += 12;
                }
                return true;
            }
            say("save failed: " + err);
            return false;
        };
        {
            std::string first = server_warning(running_servers());

            for (const std::string &w : folder.warnings) {
                first += (first.empty() ? "" : "; ") + w;
            }
            if (!first.empty()) {
                say(first);
                message_until += 14;
            }
        }
        auto reload = [&]() {
            MapData fresh;

            if (fresh.load(opt.content, err)) {
                overview.stop();
                map = std::move(fresh);
                editor.reset();
                item_ui = ItemUi();
                item_ui.choice = sprite_choice();
                drag_item = -1;
                drag_npc = -1;
                npc_ui = NpcUi();
                region = {};
                overview.start(map, files);
                sprite_usage(map, panels.floors, panels.fsprites);
                kinds.build(map, &art);
                sprite_names().build(map);
                panels.all = kinds.used(files.all());
                panels.item_sprites = kinds.usable(files.all());
                panels.spare = kinds.spare(files.all());
                panels.everything = kinds.not_character(files.all());
                say("reloaded");
            } else {
                say(err);
            }
        };
        /* quit or reload: asks first when there are unsaved changes */
        auto restore = [&]() {
            std::string what;

            if (restore_last_backup(opt.content, what, err)) {
                reload();
                say(what);
            } else {
                say("restore failed: " + err);
            }
        };
        auto request = [&](Pending what) {
            if (!editor.dirty() && what != Pending::Restore) {
                if (what == Pending::Quit) {
                    running = false;
                } else {
                    reload();
                }
                return;
            }
            pending = what;
            open_question = true;
        };

        while (running) {
            SDL_Event e;
            bool quit_asked = false;

            while (SDL_PollEvent(&e)) {
                ImGui_ImplSDL3_ProcessEvent(&e);
                if (e.type == SDL_EVENT_QUIT) {
                    quit_asked = true;
                }
            }
            const Uint64 now = SDL_GetTicksNS();
            const float dt = (float)(now - last) / 1e9f;

            last = now;
            fps = fps * 0.9 + (dt > 0 ? 1.0 / dt : 0) * 0.1;

            ImGui_ImplSDLRenderer3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            if (overview.done() && demo < 100) {
                demo++;
            }
            if (opt.click_x >= 0 && demo >= 3 && demo <= 5) { /* the demo click: move, press, release */
                const Vec at = view.camera.to_screen(tile_centre(opt.click_x, opt.click_y),
                                                     {rail_w + left_w + (io_width - rail_w - left_w - right_w) / 2,
                                                      (float)19 + (io_height - 19 - 25) / 2});

                ImGui::GetIO().AddMousePosEvent((float)at.x, (float)at.y);
                if (demo >= 4) {
                    ImGui::GetIO().AddMouseButtonEvent(opt.click_right ? ImGuiMouseButton_Right : ImGuiMouseButton_Left,
                                                       demo == 4);
                }
            }
            ImGui::NewFrame();

            ImGuiIO &io = ImGui::GetIO();
            const float menu_h = ImGui::GetFrameHeight(), bar_h = ImGui::GetFrameHeight() + 6;
            { /* the panels fit the window: each between its smallest and 45% of it, the map keeps its room */
                const float dw = io.DisplaySize.x, room = dw - rail_w - MIN_MAP;

                left_w = std::clamp(left_w, MIN_LEFT_PANEL,
                                    std::max(MIN_LEFT_PANEL, std::min(0.45f * dw, room - MIN_RIGHT_PANEL)));
                right_w = std::clamp(right_w, MIN_RIGHT_PANEL,
                                     std::max(MIN_RIGHT_PANEL, std::min(0.45f * dw, room - left_w)));
            }
            Brush &brush = editor.brush;
            const bool typing = io.WantTextInput;
            /* Tab switches the Terrain Builder between its Floors and fsprite tabs */
            const bool tab_key = !typing && !io.KeyCtrl && !io.KeyShift && workspace == Workspace::Terrain &&
                                 ImGui::IsKeyPressed(ImGuiKey_Tab, false);

            if (quit_asked) {
                request(Pending::Quit);
            }
            if (ImGui::BeginMainMenuBar()) {
                if (ImGui::BeginMenu("File")) {
                    if (ImGui::MenuItem("Save", "Ctrl+S", false, editor.dirty())) {
                        save();
                    }
                    if (ImGui::MenuItem("Import sprites...")) {
                        show_import = true;
                    }
                    if (ImGui::MenuItem("Unsaved changes...", nullptr, false, editor.dirty())) {
                        unsaved_open = true;
                    }
                    if (ImGui::MenuItem("Reload from content")) {
                        request(Pending::Reload);
                    }
                    if (ImGui::MenuItem("Undo the last save (from the backup)", nullptr, false,
                                        backup_count(opt.content) > 0)) {
                        request(Pending::Restore);
                    }
                    if (ImGui::MenuItem("Quit", "Ctrl+Q")) {
                        request(Pending::Quit);
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("Edit")) {
                    if (ImGui::MenuItem("Undo", "Ctrl+Z", false, editor.can_undo())) {
                        editor.undo();
                    }
                    if (ImGui::MenuItem("Redo", "Ctrl+Y", false, editor.can_redo())) {
                        editor.redo();
                    }
                    ImGui::Separator();
                    if (ImGui::MenuItem("Go to...", "Ctrl+F", false, workspace_info(workspace).uses_map)) {
                        goto_ui.want_open = true;
                    }
                    if (ImGui::MenuItem("Check the map...")) {
                        issues = check_map(map, &files);
                        issues_open = true;
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("View")) {
                    ImGui::MenuItem("Minimap", nullptr, &show_minimap);
                    if (ImGui::MenuItem("Reload the icons")) { /* after changing the pictures in icons/ */
                        icons.load(renderer, icons_dir);
                    }
                    ImGui::MenuItem("Grid (zoom 1 and up)", "G", &view.options.grid);
                    ImGui::MenuItem("Overview picture", nullptr, &view.options.force_overview);
                    ImGui::MenuItem("Zone tint (Zones)", nullptr, &zone_tint);
                    ImGui::MenuItem("Area names (Areas)", "N", &area_label);
                    ImGui::MenuItem("Hide walls", "H", &view.options.hide_walls);
                    ImGui::MenuItem("Transparent walls", "T", &view.options.transparent_walls);
                    ImGui::MenuItem("Light radius", "O", &view.options.light_radius);
                    ImGui::MenuItem("NPCs", "C", &view.options.show_npcs);
                    ImGui::MenuItem("Background", nullptr, &view.options.show_floors);
                    ImGui::MenuItem("Foreground", nullptr, &view.options.show_fsprites);
                    ImGui::MenuItem("Items", nullptr, &view.options.show_items);
                    if (ImGui::MenuItem("Flag colours", "L")) {
                        enter(Workspace::Flags);
                    }
                    if (ImGui::MenuItem("Go to the town", "Home")) {
                        view.centre_on(home_x, home_y);
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("Workspace")) {
                    for (int i = 0; i < WORKSPACES; i++) {
                        char key[16] = "";

                        if (workspace_key_digit(workspace_at(i)) >= 0) {
                            snprintf(key, sizeof(key), "Ctrl+%d", workspace_key_digit(workspace_at(i)));
                        }
                        if (ImGui::MenuItem(workspace_info(workspace_at(i)).name, key, workspace == workspace_at(i)) &&
                            workspace != workspace_at(i)) {
                            enter(workspace_at(i));
                        }
                    }
                    ImGui::EndMenu();
                }
                ImGui::EndMainMenuBar();
            }

            /* keys */
            if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Q, false)) {
                request(Pending::Quit);
            }
            if (io.KeyCtrl && !typing && ImGui::IsKeyPressed(ImGuiKey_F, false) && workspace_info(workspace).uses_map) {
                goto_ui.want_open = true;
            }
            if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false) && editor.dirty()) {
                save();
            }
            if (!typing) {
                if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) {
                    io.KeyShift ? editor.redo() : editor.undo();
                }
                if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y)) {
                    editor.redo();
                }
                if (!io.KeyCtrl) {
                    if (ImGui::IsKeyPressed(ImGuiKey_H, false)) {
                        view.options.hide_walls = !view.options.hide_walls;
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_T, false)) {
                        view.options.transparent_walls = !view.options.transparent_walls;
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_O, false)) {
                        view.options.light_radius = !view.options.light_radius;
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_C, false)) {
                        view.options.show_npcs = !view.options.show_npcs;
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_N, false)) {
                        area_label = !area_label;
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_L, false)) {
                        enter(Workspace::Flags);
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_G, false)) {
                        view.options.grid = !view.options.grid;
                    }
                }
                if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
                    view.centre_on(home_x, home_y);
                }
                if (io.KeyCtrl) {
                    for (int i = 0; i < WORKSPACES; i++) {
                        const int digit = workspace_key_digit((Workspace)i);

                        if (digit >= 0 && ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_0 + digit), false) &&
                            workspace != (Workspace)i) {
                            enter((Workspace)i);
                        }
                    }
                }
                if (!io.KeyCtrl) {
                    const struct {
                        ImGuiKey key;
                        Tool tool;
                    } keys[] = {{ImGuiKey_M, Tool::Item},   {ImGuiKey_V, Tool::Select}, {ImGuiKey_X, Tool::Region},
                                {ImGuiKey_B, Tool::Pencil}, {ImGuiKey_R, Tool::Rect},   {ImGuiKey_F, Tool::Fill},
                                {ImGuiKey_I, Tool::Pick},   {ImGuiKey_W, Tool::Wand},   {ImGuiKey_A, Tool::Area}};

                    for (const auto &k : keys) {
                        if (ImGui::IsKeyPressed(k.key, false) && workspace_has_tool(workspace, k.tool)) {
                            brush.tool = k.tool;
                        }
                    }
                }
            }

            if (workspace == Workspace::Terrain) {
                /* the tab decides what the brush paints, what a click selects and what is highlighted */
                brush.layer = world_layer == WorldLayer::Floor ? Layer::Floor : Layer::Fsprite;
                brush.use_layer(brush.layer);
                if (world_layer != world_layer_seen) {
                    world_layer_seen = world_layer; /* the selection stays: only what the next one takes changes */
                    apply_world_mask();
                }
            } else {
                brush.layer = workspace_info(workspace).layer;
            }
            const bool on_map = workspace_info(workspace).uses_map; /* else the middle is a table editor */
            const bool item_tool = brush.tool == Tool::Item;
            /* holding Q turns the paint tools and the wand into the Select tool, to grab and move what is under them */
            const bool grab_key = !typing && !io.KeyCtrl && ImGui::IsKeyDown(ImGuiKey_Q) &&
                                  (brush.tool == Tool::Pencil || brush.tool == Tool::Rect || brush.tool == Tool::Fill ||
                                   brush.tool == Tool::Pick || brush.tool == Tool::Wand);
            const bool select_tool = brush.tool == Tool::Select || grab_key;
            const bool region_tool = brush.tool == Tool::Region;
            const bool wand_tool = brush.tool == Tool::Wand && !grab_key;
            const bool area_tool = brush.tool == Tool::Area;
            const bool paint_tool = !select_tool && !item_tool && !region_tool && !wand_tool && !area_tool;
            const bool picks =
                    (select_tool || item_tool) && (workspace_edits_items(workspace) || workspace == Workspace::Npcs);
            /* a click selects an item or an NPC to edit it (in Move they only join the selection) */

            if (!typing && picks && item_ui.selected >= 0) {
                if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
                    editor.delete_item(item_ui.selected);
                }
                if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D, false)) {
                    const int copy = editor.duplicate_item(item_ui.selected, err);

                    if (copy >= 0) {
                        item_ui.selected = copy;
                    } else {
                        say(err);
                    }
                }
            }
            /* Escape stops what is going on, the innermost thing first: an open menu, list or question, a stroke, a dragged rectangle, an item, NPC,
               tile or area on the cursor (it stays or goes back where it was), a template on the cursor, a paste.
               Only when nothing was going on does it deselect. */
            bool stopped = false;

            const int popups = ImGui::GetCurrentContext()->OpenPopupStack.Size;
            if (!typing && popups > 0 && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                if (ImGui::GetTopMostPopupModal()) {
                    pending = Pending::None; /* the unsaved-changes question: the same as Cancel */
                }
                ImGui::ClosePopupToLevel(popups - 1, true);
                stopped = true;
            }
            if (!stopped && !typing && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                const bool doing = editor.stroking() || rect_x >= 0 || area_draw.making || area_ui.dragging ||
                                   region.making || region.moving || tile_drag.on || drag_item >= 0 || drag_npc >= 0;

                if (editor.stroking()) {
                    editor.cancel_stroke();
                }
                rect_x = rect_y = -1;
                area_draw.making = false;
                if (area_ui.dragging) {
                    area_ui.dragging = false;
                    area_ui.form = area_ui.base = map.areas[(size_t)area_ui.selected];
                    view.active_handle = -1;
                    view.area_override = nullptr;
                }
                region.making = region.moving = false;
                tile_drag = {};
                drag_item = drag_npc = -1;
                stopped = doing;
                if (!stopped && (item_ui.armed >= 0 || npc_ui.armed >= 0)) {
                    item_ui.armed = npc_ui.armed = -1;
                    stopped = true;
                }
                if (!stopped && region.pasting) {
                    region.pasting = false;
                    stopped = true;
                }
            }
            if (!stopped && !typing && portal_ui.picking && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                portal_ui.picking = false;
                stopped = true;
            }
            if (!stopped && !typing && loot_ui.picking_slot >= 0 && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                loot_ui.picking_slot = -1;
                stopped = true;
            }
            if (!stopped && !typing && spawner_ui.picking_slot >= 0 && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                spawner_ui.picking_slot = -1;
                stopped = true;
            }
            if (!stopped && !typing && portal_ui.second && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                portal_ui.second = false; /* the first click is taken back: nothing was placed yet */
                stopped = true;
            }
            if (!stopped && !typing && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                view.selected_x = view.selected_y = -1; /* the clicked tile (yellow outline, the Tile panel) */
            }
            if (!stopped && !typing && picks && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                item_ui.armed = -1;
                item_ui.selected = -1;
                npc_ui.selected = -1;
                npc_ui.armed = -1;
            }
            if (!typing && picks && npc_ui.selected >= 0 && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
                editor.move_npc(npc_ui.selected, 0, 0, err); /* off the map: a template is not deleted */
            }
            /* the clipboard keys: with a selection, or pasting into the rectangle tool */
            if (!typing && io.KeyCtrl && workspace == Workspace::Move) {
                if (ImGui::IsKeyPressed(ImGuiKey_C, false) && region.has) {
                    region.clip = editor.copy(region.x0, region.y0, region.x1, region.y1, sel_ui.mask);
                    say("copied " + std::to_string(region.clip.w) + " x " + std::to_string(region.clip.h) + " tiles");
                }
                if (ImGui::IsKeyPressed(ImGuiKey_X, false) && region.has) {
                    region.clip = editor.cut(region.x0, region.y0, region.x1, region.y1, sel_ui.mask);
                    say("cut " + std::to_string(region.clip.w) + " x " + std::to_string(region.clip.h) + " tiles");
                }
                if (ImGui::IsKeyPressed(ImGuiKey_V, false) && !region.clip.empty()) {
                    brush.tool = Tool::Region;
                    region.pasting = true;
                }
            }
            if (!typing && region.has && ImGui::IsKeyPressed(ImGuiKey_Delete, false) && region_tool &&
                workspace == Workspace::Move) {
                editor.cut(region.x0, region.y0, region.x1, region.y1, sel_ui.mask);
            }
            /* the Terrain Builder's Delete clears the tab's part of the selected tiles */
            if (!typing && workspace == Workspace::Terrain && !sel_ui.sel.tiles.empty() &&
                (select_tool || region_tool) && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
                editor.set_layer(sel_ui.sel, brush.layer, 0);
            }
            if (!stopped && !typing && ImGui::IsKeyPressed(ImGuiKey_Escape, false) && (region.pasting || region.has)) {
                region.pasting ? region.pasting = false : region.has = false;
            }
            if (!region_tool) {
                region.pasting = region.making = region.moving = false;
            }
            const SDL_FRect area = {rail_w + left_w, menu_h, io.DisplaySize.x - rail_w - left_w - right_w,
                                    io.DisplaySize.y - menu_h - bar_h};
            const ImGuiWindowFlags panel_flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings |
                                                 ImGuiWindowFlags_NoBringToFrontOnFocus;
            bool save_pressed = false;
            /* the Art workspace asked for a new item or NPC with its picture: where to go (Art = nowhere) */
            Workspace use_it = Workspace::Art;
            Art brush_art; /* ... and the ground or wall the Terrain Builder's brush takes */
            const int armed_before = item_ui.armed, npc_armed_before = npc_ui.armed;

            /* the workspace rail */
            {
                Workspace chosen = workspace;

                if (workspace_rail(chosen, area.h, icons)) {
                    enter(chosen);
                }
            }

            /* the left panel: undo and save, the workspace's tools and what they work from */
            ImGui::SetNextWindowPos(ImVec2(rail_w, menu_h));
            ImGui::SetNextWindowSize(ImVec2(left_w, area.h));
            if (ImGui::Begin("##left", nullptr, panel_flags)) {
                ImGui::PushTextWrapPos(0.0f); /* long sentences wrap instead of running off the panel */
                save_pressed = toolbar(editor);
                ImGui::Separator();
                tool_icons(editor, icons, workspace);
                ImGui::Separator();
                const bool selecting =
                        brush.tool == Tool::Select || brush.tool == Tool::Region || brush.tool == Tool::Wand;

                switch (workspace) {
                case Workspace::Terrain:
                    world_layers(world_layer, tab_key);
                    ImGui::Separator();
                    if (selecting) { /* a click or a rectangle takes the tab's part of the tiles */
                        select_options(sel_ui, false);
                        ImGui::Separator();
                    }
                    if (!selecting && brush.tool != Tool::Pick) {
                        terrain_panel(editor, store, panels);
                    } else if (brush.tool == Tool::Pick) {
                        ImGui::TextDisabled("Click a tile to take its sprite on this tab into the brush.");
                    } else {
                        ImGui::TextDisabled("Select tiles, then fill them with the brush or clear them (Delete).");
                    }
                    break;
                case Workspace::Move:
                    select_options(sel_ui, true); /* what a click or a rectangle takes: any layers together */
                    ImGui::Separator();
                    ImGui::TextDisabled(brush.tool == Tool::Region
                                                ? "Drag a rectangle; Ctrl+C, X, V copy, cut and paste it."
                                                : "Click to select; hold and drag to move.");
                    break;
                case Workspace::Flags:
                    flags_panel(editor, sel_ui, user_mask);
                    break;
                case Workspace::Zones:
                    zones_panel(editor, map);
                    break;
                case Workspace::Areas: {
                    const std::string note = area_list(editor, map, area_ui, view.hover_x >= 0 ? view.hover_x : home_x,
                                                       view.hover_y >= 0 ? view.hover_y : home_y);

                    if (!note.empty()) {
                        say(note);
                    }
                    if (area_ui.centre && area_ui.selected >= 0) {
                        const Area &a = map.areas[(size_t)area_ui.selected];

                        view.centre_on((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
                    }
                    area_ui.centre = false;
                    break;
                }
                case Workspace::Items:
                    items_panel(editor, map, item_ui, item_wizard_ui);
                    break;
                case Workspace::Pentagrams:
                    pentagram_list(editor, map, item_ui);
                    break;
                case Workspace::Spawners:
                    spawner_list(editor, map, item_ui, spawner_ui);
                    break;
                case Workspace::Loot:
                    loot_list(editor, map, item_ui, loot_ui);
                    break;
                case Workspace::Poles:
                    pole_list(editor, map, item_ui, pole_ui);
                    break;
                case Workspace::Shrines:
                    shrine_list(editor, map, item_ui, shrine_ui);
                    break;
                case Workspace::Portals:
                    if (ImGui::Button("Add a new portal...", ImVec2(-1, 0))) {
                        portal_ui.wizard.frame.start();
                    }
                    portal_wizard(editor, map, item_ui, portal_ui, portal_ui.wizard);
                    if (brush.tool == Tool::Item) {
                        portal_place_panel(map, portal_ui);
                    } else {
                        portal_list(editor, map, item_ui, portal_ui);
                    }
                    break;
                case Workspace::Recipes:
                    recipe_list(editor, map, recipe_ui);
                    break;
                case Workspace::Art:
                    art_list(art_ui, art_env());
                    break;
                case Workspace::Npcs: {
                    if (ImGui::Button("Add a new NPC...", ImVec2(-1, 0))) {
                        npc_wizard_ui.frame.start();
                    }
                    npc_wizard(editor, map, npc_ui, item_ui.choice, npc_wizard_ui);
                    const int picked = npc_list(map, npc_ui);

                    if (picked >= 0) {
                        npc_ui.selected = picked;
                        item_ui.selected = -1;
                        if (map.npcs[(size_t)picked].on_map()) {
                            view.centre_on(map.npcs[(size_t)picked].x, map.npcs[(size_t)picked].y);
                        }
                    }
                    break;
                }
                }
                ImGui::PopTextWrapPos();
            }
            ImGui::End();
            if (save_pressed) {
                save();
            }
            if (item_ui.armed != armed_before) {
                brush.tool = Tool::Item;
                npc_ui.armed = -1;
            } else if (npc_ui.armed != npc_armed_before) {
                brush.tool = Tool::Item;
                item_ui.armed = -1;
            }

            /* the right panel: what the workspace has selected */
            ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - right_w, menu_h));
            ImGui::SetNextWindowSize(ImVec2(right_w, area.h));
            if (ImGui::Begin("##right", nullptr, panel_flags)) {
                ImGui::PushTextWrapPos(0.0f); /* long sentences wrap instead of running off the panel */
                auto selection = [&]() {
                    if (!sel_ui.sel.empty() && ImGui::CollapsingHeader("Selection", ImGuiTreeNodeFlags_DefaultOpen)) {
                        const std::string note = selection_panel(editor, map, sel_ui, workspace);

                        if (!note.empty()) {
                            say(note);
                        }
                    }
                };
                auto tile = [&]() { /* the clicked tile (hovering shows a tooltip over the map) */
                                    if (ImGui::CollapsingHeader("Tile", ImGuiTreeNodeFlags_DefaultOpen)) {
                                        tile_panel(map, store, view.selected_x, view.selected_y);
                                    }
                };
                auto npc_form = [&]() {
                    std::vector<int> several(sel_ui.sel.npcs.begin(), sel_ui.sel.npcs.end());
                    const ItemPanelResult r = several.size() > 1 ? npc_bulk_panel(editor, map, npc_ui, several)
                                                                 : npc_panel(editor, map, store, npc_ui);

                    if (!r.message.empty()) {
                        say(r.message);
                    }
                    if (r.centre && npc_ui.selected >= 0) {
                        view.centre_on(map.npcs[(size_t)npc_ui.selected].x, map.npcs[(size_t)npc_ui.selected].y);
                    }
                };
                /* the form of the template being edited, from any workspace whose list has "Edit the template": true
                   when it is shown, in place of the workspace's own form */
                auto edited_template = [&]() {
                    const ItemPanelResult t = template_panel(editor, map, store, item_ui);

                    if (!t.message.empty()) {
                        say(t.message);
                    }
                    return item_ui.edit_template >= 0;
                };
                auto item_form = [&]() {
                    if (edited_template()) {
                        return;
                    }
                    const ItemPanelResult r = item_panel(editor, map, store, item_ui);
                    if (item_ui.go_to && item_ui.selected >= 0) {
                        view.centre_on(map.items[(size_t)item_ui.selected].x, map.items[(size_t)item_ui.selected].y);
                    }
                    item_ui.go_to = false;

                    if (!r.message.empty()) {
                        say(r.message);
                    }
                    if (r.centre && item_ui.selected >= 0) {
                        view.centre_on(map.items[(size_t)item_ui.selected].x, map.items[(size_t)item_ui.selected].y);
                    }
                    if (item_ui.selected < 0 && item_ui.armed < 0) {
                        ImGui::TextDisabled("Click an item on the map to edit it.");
                    }
                };

                switch (workspace) {
                case Workspace::Terrain:
                    selection();
                    tile();
                    break;
                case Workspace::Move:
                    selection();
                    if (sel_ui.sel.empty()) {
                        ImGui::TextWrapped(
                                "Select background, foreground, items and NPCs (the checkboxes on the left say "
                                "which), then drag them or use Ctrl+C, X, V. Right-click for Edit in the "
                                "Terrain Builder, Items or NPCs.");
                    }
                    break;
                case Workspace::Flags:
                    selection();
                    if (sel_ui.sel.empty()) {
                        ImGui::TextWrapped(
                                "Select tiles with the Select, Rectangle select or Wand tool to set or clear "
                                "their flags together, or choose a flag and paint it with the Pencil. Hover a tile "
                                "to see its flags.");
                    }
                    break;
                case Workspace::Zones:
                    selection();
                    {
                        const std::string note = zone_form(editor, map, zone_ui, brush.zone);

                        if (!note.empty()) {
                            say(note);
                        }
                    }
                    break;
                case Workspace::Areas: {
                    const std::string note = area_panel(editor, map, area_ui);

                    if (!note.empty()) {
                        say(note);
                    }
                    break;
                }
                case Workspace::Items:
                    item_form();
                    break;
                case Workspace::Pentagrams: {
                    if (edited_template()) {
                        break;
                    }
                    const ItemPanelResult r = pentagram_form(editor, map, store, item_ui, sel_ui.sel.items);

                    if (!r.message.empty()) {
                        say(r.message);
                    }
                    if ((r.centre || item_ui.go_to) && item_ui.selected >= 0) {
                        view.centre_on(map.items[(size_t)item_ui.selected].x, map.items[(size_t)item_ui.selected].y);
                    }
                    item_ui.go_to = false;
                    break;
                }
                case Workspace::Art:
                    if (const Art *use = art_details(art_ui, art_env())) { /* the item wizard, with this picture */
                        if (use->kind == ArtKind::Floor || use->kind == ArtKind::Wall) {
                            brush_art = *use;
                            use_it = Workspace::Terrain;
                        } else if (use->kind == ArtKind::Character) {
                            npc_wizard_ui.next = use->first;
                            npc_wizard_ui.frame.start();
                            use_it = Workspace::Npcs;
                        } else {
                            item_wizard_ui.next = *use;
                            item_wizard_ui.frame.start();
                            use_it = Workspace::Items;
                        }
                    }
                    break;
                case Workspace::Recipes:
                    recipe_help(map, recipe_ui);
                    break;
                case Workspace::Loot: {
                    if (edited_template()) {
                        break;
                    }
                    const ItemPanelResult r = loot_form(editor, map, store, item_ui, loot_ui);

                    if (!r.message.empty()) {
                        say(r.message);
                    }
                    if ((r.centre || item_ui.go_to) && item_ui.selected >= 0) {
                        view.centre_on(map.items[(size_t)item_ui.selected].x, map.items[(size_t)item_ui.selected].y);
                    }
                    item_ui.go_to = false;
                    break;
                }
                case Workspace::Poles: {
                    const ItemPanelResult r = pole_form(editor, map, store, item_ui, pole_ui);

                    if (!r.message.empty()) {
                        say(r.message);
                    }
                    if ((r.centre || item_ui.go_to) && item_ui.selected >= 0) {
                        view.centre_on(map.items[(size_t)item_ui.selected].x, map.items[(size_t)item_ui.selected].y);
                    }
                    item_ui.go_to = false;
                    break;
                }
                case Workspace::Shrines: {
                    const ItemPanelResult r = shrine_form(editor, map, store, item_ui, shrine_ui);

                    if (!r.message.empty()) {
                        say(r.message);
                    }
                    if ((r.centre || item_ui.go_to) && item_ui.selected >= 0) {
                        view.centre_on(map.items[(size_t)item_ui.selected].x, map.items[(size_t)item_ui.selected].y);
                    }
                    item_ui.go_to = false;
                    break;
                }
                case Workspace::Spawners: {
                    if (edited_template()) {
                        break;
                    }
                    const ItemPanelResult r = spawner_form(editor, map, store, item_ui, spawner_ui);

                    if (!r.message.empty()) {
                        say(r.message);
                    }
                    if ((r.centre || item_ui.go_to) && item_ui.selected >= 0) {
                        view.centre_on(map.items[(size_t)item_ui.selected].x, map.items[(size_t)item_ui.selected].y);
                    }
                    item_ui.go_to = false;
                    break;
                }
                case Workspace::Portals: {
                    const ItemPanelResult r = portal_form(editor, map, store, item_ui, portal_ui);

                    if (!r.message.empty()) {
                        say(r.message);
                    }
                    if ((r.centre || item_ui.go_to) && item_ui.selected >= 0) {
                        view.centre_on(map.items[(size_t)item_ui.selected].x, map.items[(size_t)item_ui.selected].y);
                    }
                    item_ui.go_to = false;
                    if (portal_ui.go_destination && item_ui.selected >= 0) {
                        if (const Link *l = link_of(portal_ui, item_ui.selected); l && l->dest.editable()) {
                            view.centre_on(l->dest.x, l->dest.y);
                        }
                    }
                    portal_ui.go_destination = false;
                    break;
                }
                case Workspace::Npcs:
                    if (npc_ui.selected >= 0 || sel_ui.sel.npcs.size() > 1) {
                        npc_form();
                    } else {
                        ImGui::TextDisabled("Click an NPC on the map or in the list to edit it.");
                    }
                    break;
                }
                ImGui::PopTextWrapPos();
            }
            ImGui::End();
            if (use_it != Workspace::Art) {
                enter(use_it);
            }
            if (use_it == Workspace::Terrain) {
                const bool wall = brush_art.kind == ArtKind::Wall;

                world_layer = wall ? WorldLayer::Fsprite : WorldLayer::Floor;
                brush.layer = wall ? Layer::Fsprite : Layer::Floor;
                brush.use_layer(brush.layer);
                brush.sprite = brush_art.first;
                brush.tool = Tool::Pencil;
                panels.scroll_to = brush_art.first;
            }

            /* the panels' inner edges are grips: drag to resize, double-click for the default width */
            {
                const float grip = 6;
                bool any_active = false;
                struct Edge {
                    const char *id;
                    float x; /* where the panel's inner edge is */
                    float &width;
                    bool left;
                    float def;
                };
                const Edge edges[] = {
                        {"##grip_left", rail_w + left_w, left_w, true, DEFAULT_LEFT_PANEL},
                        {"##grip_right", io.DisplaySize.x - right_w, right_w, false, DEFAULT_RIGHT_PANEL}};

                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
                for (const Edge &edge : edges) {
                    ImGui::SetNextWindowPos(ImVec2(edge.x - grip / 2, menu_h));
                    ImGui::SetNextWindowSize(ImVec2(grip, area.h));
                    if (ImGui::Begin(edge.id, nullptr,
                                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav)) {
                        ImGui::InvisibleButton("##grip", ImVec2(grip, area.h));
                        const bool active = ImGui::IsItemActive();
                        const bool hot = ImGui::IsItemHovered() || active;

                        if (hot) {
                            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                            ImGui::GetWindowDrawList()->AddRect(
                                    ImVec2(edge.x - 1, menu_h), ImVec2(edge.x + 1, menu_h + area.h),
                                    active ? IM_COL32(120, 180, 255, 255) : IM_COL32(120, 180, 255, 130));
                        }
                        if (active) {
                            edge.width = edge.left ? io.MousePos.x - rail_w : io.DisplaySize.x - io.MousePos.x;
                            any_active = true;
                        }
                        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                            edge.width = edge.def;
                        }
                    }
                    ImGui::End();
                }
                ImGui::PopStyleVar(3);
                if (keep_settings && !any_active && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                    const StudioSettings current{left_w, right_w};

                    if (current != last_saved && save_settings(settings_file, current)) {
                        last_saved = current;
                    }
                }
            }

            if (show_minimap && on_map && view.overview_picture()) {
                /* the whole map with a yellow box around what the main view shows; click or drag to go there. Drawn
                   as the map is stored (x across, y down: "grid") or as the main view draws it (a diamond: "iso");
                   zoomed 1, 2, 4 or 8 times around the camera (the +/- buttons or the wheel) */
                const float mw = 256, mh = minimap_iso ? 128.f : 256.f;
                const double last_tile = MAP_SIZE - 1;
                MiniMap mm;

                mm.iso = minimap_iso;
                mm.size = mw;
                mm.map_size = MAP_SIZE;
                mm.zoom = minimap_zoom;
                mm.centre_on(view.camera.centre);
                ImGui::SetNextWindowPos(ImVec2(area.x + area.w - mw - 12, area.y + area.h - mh - 12));
                ImGui::SetNextWindowSize(ImVec2(mw + 4, mh + 4));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2, 2));
                if (ImGui::Begin("##minimap", nullptr,
                                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar)) {
                    const ImVec2 p0 = ImGui::GetCursorScreenPos();
                    auto on_screen = [&](Vec picture) { /* a place on the zoomed picture */
                                                        return ImVec2(p0.x + (float)picture.x, p0.y + (float)picture.y);
                    };
                    auto to_mini = [&](Vec w) { /* a world point on the minimap */
                                                return on_screen(mm.to_picture(w));
                    };
                    const float edge = 0.5f / (float)MAP_SIZE,
                                f = 1.f - edge; /* the texture's first and last pixel centres */
                    ImDrawList *d = ImGui::GetWindowDrawList();

                    ImGui::SetNextItemAllowOverlap(); /* the switch drawn over it takes its own clicks */
                    ImGui::InvisibleButton("##minimapbutton", ImVec2(mw, mh));
                    const bool dragging_mini = ImGui::IsItemActive();

                    if (ImGui::IsItemHovered() && io.MouseWheel != 0) {
                        minimap_zoom = MiniMap::step(minimap_zoom, io.MouseWheel > 0 ? 1 : -1);
                    }
                    d->PushClipRect(p0, ImVec2(p0.x + mw, p0.y + mh), true);
                    if (minimap_iso) {
                        auto corner = [&](double x, double y) {
                            return to_mini(tile_centre(x, y));
                        };

                        d->AddImageQuad((ImTextureID)(uintptr_t)view.overview_picture(), corner(0, 0),
                                        corner(last_tile, 0), corner(last_tile, last_tile), corner(0, last_tile),
                                        ImVec2(edge, edge), ImVec2(f, edge), ImVec2(f, f), ImVec2(edge, f));
                        d->AddQuad(corner(0, 0), corner(last_tile, 0), corner(last_tile, last_tile),
                                   corner(0, last_tile), IM_COL32(120, 120, 140, 255));
                    } else {
                        /* the main view turned a quarter (not skewed): y runs across, x runs down; the picture is x across, so
                         it is drawn transposed */
                        auto at = [&](double bx, double by) { /* a place of the unzoomed picture */
                                                              return on_screen({(bx - mm.origin.x) * mm.zoom,
                                                                                (by - mm.origin.y) * mm.zoom});
                        };
                        const ImVec2 qa = at(0, 0), qb = at(mw, 0), qc = at(mw, mh), qd = at(0, mh);

                        d->AddImageQuad((ImTextureID)(uintptr_t)view.overview_picture(), qa, qb, qc, qd,
                                        ImVec2(edge, edge), ImVec2(edge, f), ImVec2(f, f), ImVec2(f, edge));
                        d->AddQuad(qa, qb, qc, qd, IM_COL32(120, 120, 140, 255));
                    }
                    /* what the main view shows: a rectangle in world pixels (turned, on the grid) */
                    const double hw = area.w / 2 / view.camera.zoom, hh = area.h / 2 / view.camera.zoom;
                    const Vec c = view.camera.centre;
                    const ImVec2 q[4] = {to_mini({c.x - hw, c.y - hh}), to_mini({c.x + hw, c.y - hh}),
                                         to_mini({c.x + hw, c.y + hh}), to_mini({c.x - hw, c.y + hh})};

                    d->AddQuad(q[0], q[1], q[2], q[3], IM_COL32(0, 0, 0, 255), 4.f);
                    d->AddQuad(q[0], q[1], q[2], q[3], IM_COL32(255, 220, 60, 255), 2.f);
                    d->PopClipRect();
                    if (dragging_mini) {
                        int tx, ty;

                        world_to_tile(mm.from_picture({io.MousePos.x - p0.x, io.MousePos.y - p0.y}), tx, ty);
                        view.centre_on(std::clamp(tx, 0, MAP_SIZE - 1), std::clamp(ty, 0, MAP_SIZE - 1));
                    }
                    ImGui::SetCursorScreenPos(ImVec2(p0.x + 4, p0.y + 4)); /* the switch between the two drawings */
                    for (const bool iso : {false, true}) { /* a two-sided switch: the chosen side is lit */
                        const bool chosen = minimap_iso == iso;

                        if (iso) {
                            ImGui::SameLine(0, 0);
                        }
                        ImGui::PushStyleColor(ImGuiCol_Button, chosen ? ImVec4(0.75f, 0.55f, 0.1f, 1)
                                                                      : ImVec4(0.12f, 0.14f, 0.2f, 0.85f));
                        if (ImGui::SmallButton(iso ? "Isometric" : "Grid")) {
                            minimap_iso = iso;
                        }
                        ImGui::PopStyleColor();
                    }
                    ImGui::SameLine(0, 6);
                    if (ImGui::SmallButton("-")) {
                        minimap_zoom = MiniMap::step(minimap_zoom, -1);
                    }
                    ImGui::SameLine(0, 2);
                    if (ImGui::SmallButton("+")) {
                        minimap_zoom = MiniMap::step(minimap_zoom, 1);
                    }
                    ImGui::SameLine(0, 4);
                    ImGui::Text("x%d", (int)minimap_zoom);
                }
                ImGui::End();
                ImGui::PopStyleVar();
            }
            ImGui::SetNextWindowPos(ImVec2(0, io.DisplaySize.y - bar_h));
            ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, bar_h));
            if (ImGui::Begin("##status", nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus)) {
                if (view.hover_x >= 0) {
                    const std::string where = area_names_at(map.areas, view.hover_x, view.hover_y);

                    ImGui::Text("tile %d, %d%s%s", view.hover_x, view.hover_y, where.empty() ? "" : " - ",
                                where.c_str());
                } else {
                    ImGui::TextUnformatted("tile -");
                }
                ImGui::SameLine(0, 24);
                ImGui::Text("zoom %.3g", view.camera.zoom);
                ImGui::SameLine(0, 24);
                ImGui::Text("%d chunks, %zu items, loaded in %.2f s", map.chunk_files, map.items.size(),
                            map.load_seconds);
                ImGui::SameLine(0, 24);
                if (!overview.done()) {
                    ImGui::Text("overview %d%% (painting waits for it)", (int)(overview.progress() * 100));
                } else {
                    ImGui::TextUnformatted("overview ready");
                }
                ImGui::SameLine(0, 24);
                ImGui::Text("%.0f fps", fps);
                if (!message.empty() && (double)SDL_GetTicks() / 1000 < message_until) {
                    ImGui::SameLine(0, 24);
                    ImGui::TextColored(NOTE, "%s", message.c_str());
                }
            }
            ImGui::End();

            /* hovering a tile for a moment tells what it holds */
            if (view.hover_x != tip_x || view.hover_y != tip_y) {
                tip_x = view.hover_x;
                tip_y = view.hover_y;
                tip_since = (double)SDL_GetTicks() / 1000;
            }
            if (on_map && !io.WantCaptureMouse && view.hover_x >= 0 && !view.grabbing && !editor.stroking() &&
                !ImGui::IsMouseDown(ImGuiMouseButton_Left) && (double)SDL_GetTicks() / 1000 - tip_since > 0.5) {
                tile_tooltip(map, view.hover_x, view.hover_y);
            }
            if (on_map) {
                map_bar(workspace, view.options, zone_tint, area_label,
                        mode_line(workspace, editor, map, sel_ui, item_ui, npc_ui), area.x, area.y);
            } else { /* the table editor fills the middle */
                ImGui::SetNextWindowPos(ImVec2(area.x, area.y));
                ImGui::SetNextWindowSize(ImVec2(area.w, area.h));
                if (ImGui::Begin("##tables", nullptr, panel_flags)) {
                    ImGui::PushTextWrapPos(0.0f); /* long sentences wrap instead of running off the panel */
                    if (workspace == Workspace::Art) {
                        art_preview(art_ui, art_env());
                    } else {
                        const std::string note = recipe_editor(editor, map, recipe_ui);

                        if (!note.empty()) {
                            say(note);
                        }
                    }
                    ImGui::PopTextWrapPos();
                }
                ImGui::End();
            }

            /* the unsaved-changes question */
            if (open_question) {
                ImGui::OpenPopup("Unsaved changes");
                open_question = false;
            }
            if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                if (pending == Pending::Restore) {
                    ImGui::Text("This puts back the files of the last save from the backup\n"
                                "(%s/.studio-backup) and reloads: edits not saved are lost.",
                                opt.content.c_str());
                } else {
                    ImGui::Text("%d files have changes that are not saved.", (int)editor.unsaved_files().size());
                }
                auto done_with = [&](bool saved_or_discarded) {
                    ImGui::CloseCurrentPopup();
                    if (saved_or_discarded) {
                        if (pending == Pending::Quit) {
                            running = false;
                        } else if (pending == Pending::Reload) {
                            reload();
                        } else if (pending == Pending::Restore) {
                            restore();
                        }
                    }
                    pending = Pending::None;
                };

                if (pending != Pending::Restore) {
                    if (ImGui::Button("Save")) {
                        done_with(save());
                    }
                    ImGui::SameLine();
                }
                if (ImGui::Button(pending == Pending::Restore ? "Restore" : "Discard")) {
                    done_with(true);
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) {
                    done_with(false);
                }
                ImGui::EndPopup();
            }

            /* the map: what the view shows and what the mouse paints */
            view.options.flag_mask = 0; /* flags, zones and area names show only in their own workspace */
            if (workspace == Workspace::Flags) {
                view.options.flag_mask = user_mask; /* only the flags whose box is ticked */
            }
            view.options.zone_overlay = workspace == Workspace::Zones && zone_tint;
            view.options.area_names = workspace == Workspace::Areas && area_label;
            /* the clicked-tile box and the tile panel are World's; the others show their own selection */
            view.select_on_click = select_tool && workspace == Workspace::Terrain;
            if (workspace != Workspace::Terrain) {
                view.selected_x = view.selected_y = -1;
            }
            /* the cursor follows what the layer works on; Select and Place pick the object's own tile, the rectangle
               and the wand only highlight it (their corners are the tile under the cursor) */
            view.snap_to_object = select_tool || item_tool;
            view.targets = {false, false, false, true}; /* the paint tools point at the tile under the cursor */
            const bool dragging_something = tile_drag.on || drag_item >= 0 || drag_npc >= 0 || region.moving;
            if (workspace == Workspace::Areas ||
                dragging_something) { /* a grab shows its ghost and target, not a tile */
                view.targets = {};
            } else if ((select_tool || item_tool || region_tool || wand_tool) && !dragging_something) {
                /* a click lands on the topmost thing the workflow works on: NPC, item, fsprite, floor */
                const SelectMask &m = sel_ui.mask;
                Targets tg;

                switch (workspace) {
                case Workspace::Terrain:
                    tg.fsprite = world_layer == WorldLayer::Fsprite;
                    tg.floor = true;
                    break;
                case Workspace::Move:
                    tg.npc = m.npcs;
                    tg.item = m.items;
                    tg.fsprite = m.tiles && (m.parts & PART_FSPRITE);
                    tg.floor = m.tiles && (m.parts & PART_FLOOR);
                    break;
                case Workspace::Items:
                case Workspace::Pentagrams:
                case Workspace::Portals:
                case Workspace::Spawners:
                case Workspace::Loot:
                case Workspace::Poles:
                case Workspace::Shrines:
                    tg.item = true;
                    break;
                case Workspace::Npcs:
                    tg.npc = true;
                    break;
                default:
                    tg.floor = true;
                    break;
                }
                view.targets = tg;
            }
            view.edge_drag = region.making || rect_x >= 0;
            view.update(area, !io.WantCaptureMouse && on_map, dt);
            view.tags.clear();
            view.wires.clear();
            view.rings.clear();
            if (workspace == Workspace::Portals) {
                refresh_links(map, portal_ui, item_ui.selected);
                portal_overlay(map, portal_ui, item_ui.selected, view);
            }
            if (workspace == Workspace::Spawners) {
                spawner_overlay(map, item_ui.selected, view);
            }
            if (workspace == Workspace::Loot) {
                loot_overlay(map, item_ui.selected, view);
            }
            if (workspace == Workspace::Poles) {
                pole_overlay(map, view);
            }
            if (workspace == Workspace::Shrines) {
                shrine_overlay(map, view);
            }
            if (workspace == Workspace::Pentagrams) {
                for (const PentagramLabel &l : pentagram_labels(map)) {
                    view.tags.push_back({l.x, l.y, "#" + std::to_string(l.number) + " L" + std::to_string(l.level),
                                         (Uint8)(l.duplicate ? 255 : 255), (Uint8)(l.duplicate ? 130 : 230),
                                         (Uint8)(l.duplicate ? 80 : 255)});
                }
            }
            if (on_map) {
                view.draw_area_names(area);
                view.draw_tags(area);
                view.draw_wires(area);
            }
            view.markers.clear();
            view.ghosts.clear();

            /* the named areas: a click on a name chooses the area, its eight handles move its edges */
            bool area_busy = false;
            const bool area_mode = workspace == Workspace::Areas;

            view.selected_area = area_mode ? area_ui.selected : -1;
            view.area_override = area_ui.dragging ? &area_ui.form : nullptr;
            if (area_mode && select_tool && !io.WantCaptureMouse && overview.done() && !view.grabbing &&
                ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                const int handle = area_ui.selected >= 0 ? view.area_handle_at(io.MousePos.x, io.MousePos.y) : -1;
                const int label = view.options.area_names ? view.area_label_at(io.MousePos.x, io.MousePos.y) : -1;

                if (handle >= 0) {
                    area_ui.form = area_ui.base = map.areas[(size_t)area_ui.selected];
                    area_ui.form_for = area_ui.selected;
                    area_ui.dragging = true;
                    area_grab_x = view.cursor_x;
                    area_grab_y = view.cursor_y;
                    view.active_handle = handle;
                    area_busy = true;
                } else if (label >= 0) {
                    area_ui.selected = label;
                    area_busy = true;
                } else if (view.hover_x >=
                           0) { /* a click inside an area chooses the smallest one there, outside none */
                    area_ui.selected = area_index_at(map.areas, view.hover_x, view.hover_y);
                }
            }
            if (area_ui.dragging) {
                area_busy = true;
                if (view.cursor_x >= 0 && !io.WantCaptureMouse) {
                    /* the edge moves by how far the cursor has moved since the grab: pressing a handle must not
                       move it, whichever tile the handle's square covers */
                    const int sx = MapView::area_handle_sx(view.active_handle),
                              sy = MapView::area_handle_sy(view.active_handle);
                    const int mx = view.cursor_x - area_grab_x, my = view.cursor_y - area_grab_y;
                    const Area &was = area_ui.base;

                    if (sx < 0) {
                        area_ui.form.x1 = std::clamp(was.x1 + mx, 0, area_ui.form.x2);
                    } else if (sx > 0) {
                        area_ui.form.x2 = std::clamp(was.x2 + mx, area_ui.form.x1, MAP_SIZE - 1);
                    }
                    if (sy < 0) {
                        area_ui.form.y1 = std::clamp(was.y1 + my, 0, area_ui.form.y2);
                    } else if (sy > 0) {
                        area_ui.form.y2 = std::clamp(was.y2 + my, area_ui.form.y1, MAP_SIZE - 1);
                    }
                }
                if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                    std::string why;

                    if (!editor.edit_area(area_ui.selected, area_ui.form, why)) {
                        say(why);
                    }
                    area_ui.form = area_ui.base = map.areas[(size_t)area_ui.selected];
                    area_ui.dragging = false;
                    view.active_handle = -1;
                    view.area_override = nullptr;
                }
            }
            if (!stopped && !typing && area_mode && select_tool && area_ui.selected >= 0 && !area_ui.dragging &&
                ImGui::IsKeyPressed(ImGuiKey_Escape, false) && item_ui.selected < 0 && npc_ui.selected < 0) {
                area_ui.selected = -1;
            }
            const bool can_paint = on_map && overview.done() && !view.grabbing && !area_busy;
            const bool over_map = (!io.WantCaptureMouse || view.edge_scrolling) && view.hover_x >= 0;
            /* Portals: Alt+click goes to where a portal leads (or back to a portal), and while a destination is being
               picked the click belongs to that; neither selects, drags or paints */
            const bool alt_jump = workspace == Workspace::Portals && io.KeyAlt && !portal_ui.picking;
            const bool clicks_free =
                    !alt_jump && !portal_ui.picking && spawner_ui.picking_slot < 0 && loot_ui.picking_slot < 0;

            if (editor.stroking() && (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || view.grabbing)) {
                editor.end_stroke();
            }
            if (rect_x >= 0 && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                if (over_map && can_paint) {
                    editor.paint_rect(rect_x, rect_y, view.hover_x, view.hover_y);
                }
                rect_x = rect_y = -1;
            }
            if (paint_tool && can_paint && over_map) {
                const bool pressed = ImGui::IsMouseClicked(ImGuiMouseButton_Left);

                switch (brush.tool) {
                case Tool::Pencil:
                    if (pressed) {
                        editor.begin_stroke();
                    }
                    if (editor.stroking()) {
                        editor.stroke_to(view.hover_x, view.hover_y);
                    }
                    break;
                case Tool::Rect:
                    if (pressed) {
                        rect_x = view.hover_x;
                        rect_y = view.hover_y;
                    }
                    break;
                case Tool::Fill:
                    if (pressed && !editor.fill(view.hover_x, view.hover_y, err)) {
                        say(err);
                    }
                    break;
                case Tool::Pick:
                    if (pressed) {
                        editor.pick(view.hover_x, view.hover_y);
                        panels.scroll_to = brush.sprite; /* the palette follows the eyedropper */
                        brush.tool = Tool::Pencil;
                    }
                    break;
                case Tool::Select:
                case Tool::Region:
                case Tool::Wand:
                case Tool::Item:
                case Tool::Area:
                    break;
                }
            }
            if (!area_mode || !area_tool) {
                area_draw.making = false;
            } else if (can_paint && over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                area_draw = {true, view.hover_x, view.hover_y};
            }
            if (area_draw.making) { /* the new area: a rectangle dragged out, made when the button is let go */
                const int hx = over_map ? view.hover_x : area_draw.x, hy = over_map ? view.hover_y : area_draw.y;

                view.markers.push_back({area_draw.x, area_draw.y, hx, hy, 255, 200, 0});
                if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                    area_draw.making = false;
                    if (over_map) {
                        const int made =
                                editor.add_area({std::min(area_draw.x, hx), std::min(area_draw.y, hy),
                                                 std::max(area_draw.x, hx), std::max(area_draw.y, hy), "New area", 0},
                                                err);

                        if (made >= 0) {
                            area_ui.selected = made;
                            brush.tool = Tool::Select;
                            say("new area: give it a name in the form on the right");
                        } else {
                            say(err);
                        }
                    }
                }
            }
            /* a grabbed item or NPC moves by how far the cursor has moved, not to the tile under the cursor: grabbing
               a tall sprite by its head must not move it */
            int drag_tx = -1, drag_ty = -1;

            if (drag_item >= 0 || drag_npc >= 0) {
                const int ox = drag_item >= 0 ? map.items[(size_t)drag_item].x : map.npcs[(size_t)drag_npc].x;
                const int oy = drag_item >= 0 ? map.items[(size_t)drag_item].y : map.npcs[(size_t)drag_npc].y;

                drag_tx = std::clamp(ox + view.cursor_x - drag_grab_x, 0, MAP_SIZE - 1);
                drag_ty = std::clamp(oy + view.cursor_y - drag_grab_y, 0, MAP_SIZE - 1);
            }
            if (drag_item >= 0 && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) { /* the drop */
                const PlacedItem &d = map.items[(size_t)drag_item];

                if (over_map && can_paint && (drag_tx != d.x || drag_ty != d.y) &&
                    !editor.move_item(drag_item, drag_tx, drag_ty, err)) {
                    say(err);
                }
                drag_item = -1;
            }
            if (wand_tool && can_paint && over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                Editor::combine(sel_ui.sel, editor.select_connected(view.hover_x, view.hover_y, sel_ui.mask),
                                modifier_mode(io));
                if (sel_ui.sel.empty()) {
                    say("nothing there matches the layers and the flag filter");
                }
            }
            if (spawner_ui.picking_slot >= 0 && can_paint && over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                if (item_ui.selected >= 0 && !map.items[(size_t)item_ui.selected].deleted) {
                    TomlTable fields = map.items[(size_t)item_ui.selected].table;

                    set_item_slot(fields, (size_t)spawner_ui.picking_slot,
                                  encode_position(view.cursor_x, view.cursor_y));
                    editor.replace_item(item_ui.selected, fields, err);
                    if (!err.empty()) {
                        say(err);
                    }
                }
                spawner_ui.picking_slot = -1;
            }
            if (loot_ui.picking_slot >= 0 && can_paint && over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                if (item_ui.selected >= 0 && !map.items[(size_t)item_ui.selected].deleted) {
                    TomlTable fields = map.items[(size_t)item_ui.selected].table;

                    set_item_slot(fields, (size_t)loot_ui.picking_slot, encode_position(view.cursor_x, view.cursor_y));
                    editor.replace_item(item_ui.selected, fields, err);
                    if (!err.empty()) {
                        say(err);
                    }
                }
                loot_ui.picking_slot = -1;
            }
            if (alt_jump && can_paint && over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                int jx = 0, jy = 0;

                if (portal_jump(map, portal_ui, view.cursor_x, view.cursor_y, jx, jy)) {
                    view.centre_on(jx, jy);
                } else {
                    say("no portal here, and nothing leads to this tile");
                }
            }
            if (portal_ui.picking && can_paint && over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                if (item_ui.selected >= 0 && !map.items[(size_t)item_ui.selected].deleted) {
                    const PlacedItem &sel = map.items[(size_t)item_ui.selected];
                    TomlTable fields = sel.table;

                    if (set_destination(fields, sel.x, sel.y, view.cursor_x, view.cursor_y)) {
                        editor.replace_item(item_ui.selected, fields, err);
                        if (!err.empty()) {
                            say(err);
                        }
                    }
                }
                portal_ui.picking = false;
            }
            const bool portal_place = workspace == Workspace::Portals && item_tool;

            if (!portal_place) {
                portal_ui.second = false;
            }
            if (portal_place && clicks_free && can_paint && over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                const PortalRecipe &recipe = PORTAL_RECIPES[portal_ui.recipe];

                if (!portal_ui.second) {
                    if (editor.can_place(-1, view.cursor_x, view.cursor_y, err)) {
                        portal_ui.second = true;
                        portal_ui.first_x = view.cursor_x;
                        portal_ui.first_y = view.cursor_y;
                    } else {
                        say(err);
                    }
                } else {
                    const int made = editor.add_portal(portal_ui.tmpl_a, portal_ui.first_x, portal_ui.first_y,
                                                       recipe.driver_b ? portal_ui.tmpl_b : -1, view.cursor_x,
                                                       view.cursor_y, err);

                    if (made >= 0) {
                        item_ui.selected = made;
                        portal_ui.second = false;
                        say(recipe.driver_b ? "placed both ends: they lead to each other" : "placed the portal");
                    } else {
                        say(err);
                    }
                }
            }
            /* Poles and Shrines: the Place tool makes a whole new pole, or a shrine with its room, on one click */
            const bool pole_place = workspace == Workspace::Poles && item_tool;
            const bool shrine_place = workspace == Workspace::Shrines && item_tool;

            shrine_ui.area = shrine_place && over_map ? area_names_at(map.areas, view.cursor_x, view.cursor_y) : "";
            shrine_ui.blocked = shrine_place && over_map ? shrine_blocked(map, shrine_stamp(shrine_ui.facing),
                                                                          view.cursor_x, view.cursor_y)
                                                         : "";
            if ((pole_place || shrine_place) && clicks_free && can_paint && over_map &&
                ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                const int made = pole_place ? editor.add_pole(view.cursor_x, view.cursor_y, pole_ui.exp, err)
                                            : editor.add_shrine(shrine_ui.facing, view.cursor_x, view.cursor_y,
                                                                shrine_ui.name, err);

                if (made >= 0) {
                    item_ui.selected = made;
                    brush.tool = Tool::Select;
                    say(pole_place ? "placed a pole with the next free bit"
                                   : "built the shrine and its room; it has the next free bit");
                } else {
                    say(err);
                }
            }
            if (select_tool && clicks_free && can_paint && over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                /* a press inside the selection grabs all of it; elsewhere it selects the tile, which is grabbed too
                   unless an item or an NPC stands there (those are grabbed on their own) */
                const bool modifier = io.KeyShift || io.KeyCtrl;
                const auto selected_here = [&]() { /* a selected tile, item or NPC is under the cursor */
                                                   const int at = view.hover_x + view.hover_y * MAP_SIZE;
                                                   const int item = map.item_at(view.hover_x, view.hover_y);

                                                   return sel_ui.sel.tiles.count(at) > 0 ||
                                                          (item >= 0 && sel_ui.sel.items.count(item) > 0) ||
                                                          (map.npc_at[(size_t)at] >= 0 &&
                                                           sel_ui.sel.npcs.count(map.npc_at[(size_t)at]) > 0);
                };
                const bool in_selection = selected_here();

                if (!(in_selection && !modifier)) {
                    SelectMask take = sel_ui.mask;

                    if (workspace == Workspace::Move) { /* a click takes only the topmost thing it landed on */
                        take.npcs = take.npcs && view.found == Found::Npc;
                        take.items = take.items && view.found == Found::Item;
                        take.tiles = take.tiles && (view.found == Found::Fsprite || view.found == Found::Floor);
                    }
                    Editor::combine(sel_ui.sel, editor.select_at(view.hover_x, view.hover_y, take), modifier_mode(io));
                }
                if (!modifier && workspace == Workspace::Move && selected_here()) {
                    tile_drag.on = true;
                    tile_drag.ax = view.cursor_x;
                    tile_drag.ay = view.cursor_y;
                    tile_drag.sel = sel_ui.sel;
                }
            }
            if (tile_drag.on) {
                const int dx = over_map ? view.cursor_x - tile_drag.ax : 0,
                          dy = over_map ? view.cursor_y - tile_drag.ay : 0;

                if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) { /* the grabbed tiles follow the cursor */
                    int shown = 0;

                    if (dx || dy) { /* the grabbed floor and objects, where they would land */
                        for (const unsigned part : {(unsigned)PART_FLOOR, (unsigned)PART_FSPRITE}) {
                            int n = 0;

                            for (int t : tile_drag.sel.tiles) {
                                const Tile &from = map.tiles[(size_t)t];
                                const int sprite = part == PART_FLOOR ? from.sprite : from.fsprite;

                                if ((sel_ui.mask.parts & part) && sprite && n++ < 2500) {
                                    view.ghosts.push_back({t % MAP_SIZE + dx, t / MAP_SIZE + dy, sprite});
                                }
                            }
                        }
                        for (int i : tile_drag.sel.items) {
                            if (i < (int)map.items.size() && !map.items[(size_t)i].deleted) {
                                view.ghosts.push_back({map.items[(size_t)i].x + dx, map.items[(size_t)i].y + dy,
                                                       map.items[(size_t)i].sprite});
                            }
                        }
                        for (int i : tile_drag.sel.npcs) {
                            if (i < (int)map.npcs.size() && map.npcs[(size_t)i].on_map()) {
                                const Npc &n = map.npcs[(size_t)i];

                                view.ghosts.push_back(
                                        {n.x + dx, n.y + dy, n.sprite + idle_sprite_offset(n.standing_dir())});
                            }
                        }
                    }
                    for (int i : tile_drag.sel.items) {
                        if ((dx || dy) && i < (int)map.items.size() && !map.items[(size_t)i].deleted) {
                            view.markers.push_back({map.items[(size_t)i].x + dx, map.items[(size_t)i].y + dy,
                                                    map.items[(size_t)i].x + dx, map.items[(size_t)i].y + dy, 80, 255,
                                                    80});
                        }
                    }
                    for (int i : tile_drag.sel.npcs) {
                        if ((dx || dy) && i < (int)map.npcs.size() && map.npcs[(size_t)i].on_map()) {
                            view.markers.push_back({map.npcs[(size_t)i].x + dx, map.npcs[(size_t)i].y + dy,
                                                    map.npcs[(size_t)i].x + dx, map.npcs[(size_t)i].y + dy, 80, 255,
                                                    80});
                        }
                    }
                    for (int t : tile_drag.sel.tiles) {
                        if ((dx || dy) && shown++ < 3000) {
                            view.markers.push_back({t % MAP_SIZE + dx, t / MAP_SIZE + dy, t % MAP_SIZE + dx,
                                                    t / MAP_SIZE + dy, 80, 255, 80});
                        }
                    }
                } else { /* let go: they land there */
                    if (over_map && can_paint && (dx || dy)) {
                        std::vector<std::pair<int, int>> item_to, npc_to; /* where the selected items and NPCs land */

                        for (int i : tile_drag.sel.items) {
                            if (i < (int)map.items.size() && !map.items[(size_t)i].deleted) {
                                item_to.push_back({map.items[(size_t)i].x + dx, map.items[(size_t)i].y + dy});
                            }
                        }
                        for (int i : tile_drag.sel.npcs) {
                            if (i < (int)map.npcs.size() && map.npcs[(size_t)i].on_map()) {
                                npc_to.push_back({map.npcs[(size_t)i].x + dx, map.npcs[(size_t)i].y + dy});
                            }
                        }
                        if (editor.move_selection(tile_drag.sel, dx, dy, err, sel_ui.mask)) {
                            Selection moved;

                            for (int t : tile_drag.sel.tiles) {
                                moved.tiles.insert((t % MAP_SIZE + dx) + (t / MAP_SIZE + dy) * MAP_SIZE);
                            }
                            for (const auto &to : item_to) {
                                if (MapData::inside(to.first, to.second) && map.item_at(to.first, to.second) >= 0) {
                                    moved.items.insert(map.item_at(to.first, to.second));
                                }
                            }
                            for (const auto &to : npc_to) {
                                if (MapData::inside(to.first, to.second) &&
                                    map.npc_at[(size_t)to.first + (size_t)to.second * MAP_SIZE] >= 0) {
                                    moved.npcs.insert(map.npc_at[(size_t)to.first + (size_t)to.second * MAP_SIZE]);
                                }
                            }
                            sel_ui.sel = moved;
                        } else {
                            say(err);
                        }
                    }
                    tile_drag = {};
                }
            }
            if (on_map && over_map && overview.done() && ImGui::IsMouseReleased(ImGuiMouseButton_Right) &&
                io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < 16) { /* a right click that did not pan */
                context = map_menu_at(map, view.hover_x, view.hover_y);
                ImGui::OpenPopup("map_menu");
            }
            if (issues_open) {
                ImGui::OpenPopup("Map check");
                issues_open = false;
            }
            ImGui::SetNextWindowSize(ImVec2(620, 380), ImGuiCond_Appearing);
            if (ImGui::BeginPopup("Map check")) {
                if (issues.empty()) {
                    ImGui::Text("Nothing wrong found.");
                } else {
                    ImGui::Text("%zu problems (click one to go there)", issues.size());
                }
                ImGui::Separator();
                ImGui::BeginChild("##issues", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()));
                for (size_t i = 0; i < issues.size(); i++) {
                    ImGui::PushID((int)i);
                    if (ImGui::Selectable(issues[i].text.c_str()) && issues[i].x >= 0) {
                        view.centre_on(issues[i].x, issues[i].y);
                    }
                    ImGui::PopID();
                }
                ImGui::EndChild();
                if (ImGui::Button("Check again")) {
                    issues = check_map(map, &files);
                }
                ImGui::SameLine();
                if (ImGui::Button("Close")) {
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            if (unsaved_open) {
                ImGui::OpenPopup("Unsaved changes list");
                unsaved_open = false;
            }
            if (const int made = import_window(item_ui.choice, show_import); made > 0) {
                say("sprite " + std::to_string(made) + " imported");
            }
            ImGui::SetNextWindowSize(ImVec2(480, 360), ImGuiCond_Appearing);
            if (ImGui::BeginPopup("Unsaved changes list")) {
                const std::vector<std::string> unsaved = editor.unsaved_files();

                ImGui::Text("A save writes %zu unsaved", unsaved.size());
                ImGui::Separator();
                ImGui::BeginChild("##unsavedfiles", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()));
                for (const std::string &f : unsaved) {
                    ImGui::TextUnformatted(f.c_str());
                }
                ImGui::EndChild();
                if (ImGui::Button("Save now")) {
                    save();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Close")) {
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            if (on_map) {
                GotoHit found;

                if (goto_popup(goto_ui, map, found)) {
                    view.centre_on(found.x, found.y);
                    if (found.kind == GotoHit::Kind::Item) {
                        item_ui.selected = workspace_takes_item(workspace, map.items[(size_t)found.index].table)
                                                   ? found.index
                                                   : -1;
                        npc_ui.selected = -1;
                    } else if (found.kind == GotoHit::Kind::Npc) {
                        npc_ui.selected = found.index;
                        item_ui.selected = -1;
                    } else if (found.kind == GotoHit::Kind::Area) {
                        area_ui.selected = found.index;
                    }
                }
                MenuJump jump;
                const std::string told =
                        map_menu("map_menu", context, editor, map, workspace, item_ui, npc_ui, sel_ui, area_ui, jump);

                if (!told.empty()) {
                    say(told);
                }
                if (jump.go && *jump.go != workspace) {
                    enter(*jump.go);
                    if (!jump.route.empty()) { /* only the kind of thing that workspace edits comes along */
                        sel_ui.sel = jump.route;
                    }
                    if (*jump.go == Workspace::Terrain && jump.terrain_tab >= 0) {
                        world_layer = jump.terrain_tab == 0 ? WorldLayer::Floor : WorldLayer::Fsprite;
                        brush.layer = jump.terrain_tab == 0 ? Layer::Floor : Layer::Fsprite;
                        brush.use_layer(brush.layer);
                        brush.sprite = jump.terrain_sprite;
                        brush.tool = Tool::Pencil;
                        panels.scroll_to = jump.terrain_sprite;
                    }
                }
            }
            if (picks && clicks_free && !portal_place && !pole_place && !shrine_place && can_paint && over_map &&
                ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                const int npc = sel_ui.mask.npcs || item_tool
                                        ? map.npc_at[(size_t)view.hover_x + (size_t)view.hover_y * MAP_SIZE]
                                        : -1;
                int at = sel_ui.mask.items || item_tool ? map.item_at(view.hover_x, view.hover_y) : -1;

                if (at >= 0 && !workspace_takes_item(workspace, map.items[(size_t)at].table)) {
                    at = -1; /* another family's item: edited in its own workspace */
                }

                if (npc_ui.armed >= 0 && item_tool) {
                    const int made = editor.add_npc(npc_ui.armed, view.hover_x, view.hover_y, err);

                    if (made >= 0) {
                        npc_ui.selected = made;
                        item_ui.selected = -1;
                    } else {
                        say(err);
                    }
                } else if (npc >= 0 && item_ui.armed < 0) {
                    npc_ui.selected = npc;
                    item_ui.selected = -1;
                    drag_npc = npc;
                    drag_grab_x = view.cursor_x;
                    drag_grab_y = view.cursor_y;
                } else if (at >= 0) {
                    item_ui.selected = at;
                    npc_ui.selected = -1;
                    drag_item = at;
                    drag_grab_x = view.cursor_x;
                    drag_grab_y = view.cursor_y;
                } else if (item_tool && item_ui.armed >= 0) {
                    int made = -1;

                    if (!editor.place_template(item_ui.armed, view.hover_x, view.hover_y, made, err)) {
                        say(err);
                    } else if (made >= 0) {
                        item_ui.selected = made;
                        npc_ui.selected = -1;
                    }
                } else {
                    item_ui.selected = -1;
                    npc_ui.selected = -1;
                }
            }
            if (drag_npc >= 0 && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) { /* the NPC's drop */
                const Npc &d = map.npcs[(size_t)drag_npc];

                if (over_map && can_paint && (drag_tx != d.x || drag_ty != d.y) &&
                    !editor.move_npc(drag_npc, drag_tx, drag_ty, err)) {
                    say(err);
                }
                drag_npc = -1;
            }
            if (picks) { /* the selected item and NPC, what is being dragged, the armed template */
                if (item_ui.selected >= 0 && !map.items[(size_t)item_ui.selected].deleted) {
                    const PlacedItem &sel = map.items[(size_t)item_ui.selected];

                    view.markers.push_back({sel.x, sel.y, sel.x, sel.y, 0, 220, 255});
                }
                if (npc_ui.selected >= 0 && map.npcs[(size_t)npc_ui.selected].on_map()) {
                    const Npc &sel = map.npcs[(size_t)npc_ui.selected];

                    view.markers.push_back({sel.x, sel.y, sel.x, sel.y, 255, 120, 255});
                }
                if (over_map && npc_ui.armed >= 0) {
                    std::string ignored;
                    const bool ok = editor.can_place_npc(-1, view.hover_x, view.hover_y, ignored);

                    view.markers.push_back({view.hover_x, view.hover_y, view.hover_x, view.hover_y,
                                            (Uint8)(ok ? 80 : 255), (Uint8)(ok ? 255 : 60), 255});
                }
                if (over_map && drag_item >= 0) {
                    view.ghosts.push_back({drag_tx, drag_ty, map.items[(size_t)drag_item].sprite});
                }
                if (over_map && drag_npc >= 0) {
                    const Npc &g = map.npcs[(size_t)drag_npc];

                    view.ghosts.push_back({drag_tx, drag_ty, g.sprite + idle_sprite_offset(g.standing_dir())});
                }
                if (over_map && item_ui.armed >= 0 && item_ui.armed < (int)map.item_templates.size()) {
                    const TomlValue *sp = toml_find(map.item_templates[(size_t)item_ui.armed].table, "sprite");

                    if (sp && !sp->array.empty()) {
                        view.ghosts.push_back({view.hover_x, view.hover_y, (int)sp->array[0].integer});
                    }
                }
                if (over_map && npc_ui.armed >= 0 && npc_ui.armed < (int)map.npcs.size()) {
                    const Npc &g = map.npcs[(size_t)npc_ui.armed];

                    view.ghosts.push_back(
                            {view.hover_x, view.hover_y, g.sprite + idle_sprite_offset(g.standing_dir())});
                }
                if (over_map && (drag_item >= 0 || item_ui.armed >= 0)) {
                    const int px = drag_item >= 0 ? drag_tx : view.hover_x,
                              py = drag_item >= 0 ? drag_ty : view.hover_y;
                    std::string ignored;
                    const bool ok = editor.can_place(drag_item, px, py, ignored);

                    view.markers.push_back({px, py, px, py, (Uint8)(ok ? 80 : 255), (Uint8)(ok ? 255 : 60), 80});
                }
                if (over_map && drag_npc >= 0) {
                    std::string ignored;
                    const bool ok = editor.can_place_npc(drag_npc, drag_tx, drag_ty, ignored);

                    view.markers.push_back(
                            {drag_tx, drag_ty, drag_tx, drag_ty, (Uint8)(ok ? 80 : 255), (Uint8)(ok ? 255 : 60), 80});
                }
            }
            if (region_tool && can_paint) { /* the rectangle: make it, move it, paste into it */
                const bool inside = region.has && over_map && view.hover_x >= std::min(region.x0, region.x1) &&
                                    view.hover_x <= std::max(region.x0, region.x1) &&
                                    view.hover_y >= std::min(region.y0, region.y1) &&
                                    view.hover_y <= std::max(region.y0, region.y1);

                if (over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    if (region.pasting) {
                        std::string note;

                        if (editor.paste(region.clip, view.hover_x, view.hover_y, note) && note.empty()) {
                            region.has = true;
                            region.x0 = view.hover_x;
                            region.y0 = view.hover_y;
                            region.x1 = view.hover_x + region.clip.w - 1;
                            region.y1 = view.hover_y + region.clip.h - 1;
                        } else if (!note.empty()) {
                            say(note);
                        }
                    } else if (inside && workspace == Workspace::Move && !io.KeyShift && !io.KeyCtrl) {
                        region.moving = true;
                        region.ax = view.hover_x;
                        region.ay = view.hover_y;
                    } else {
                        region.making = true;
                        region.base = sel_ui.sel;
                        region.has = false;
                        region.ax = view.hover_x;
                        region.ay = view.hover_y;
                    }
                }
            }
            if ((region.making || region.moving) && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) { /* the release */
                if (over_map && region.making) {
                    region.x0 = region.ax;
                    region.y0 = region.ay;
                    region.x1 = view.hover_x;
                    region.y1 = view.hover_y;
                    region.has = !io.KeyShift && !io.KeyCtrl; /* a Shift or Ctrl drag only edits the collection */
                    sel_ui.sel = region.base; /* Ctrl takes the rectangle out of the selection from before the drag */
                    Editor::combine(sel_ui.sel,
                                    editor.select_rect(region.x0, region.y0, region.x1, region.y1, sel_ui.mask),
                                    modifier_mode(io));
                } else if (over_map && region.moving) {
                    const int dx = view.hover_x - region.ax, dy = view.hover_y - region.ay;

                    if (dx || dy) {
                        const int nx = std::min(region.x0, region.x1) + dx, ny = std::min(region.y0, region.y1) + dy;
                        std::string note;

                        if (editor.move_region(region.x0, region.y0, region.x1, region.y1, nx, ny, note, sel_ui.mask) &&
                            note.empty()) {
                            const int w = std::abs(region.x1 - region.x0), h = std::abs(region.y1 - region.y0);

                            region.x0 = nx;
                            region.y0 = ny;
                            region.x1 = nx + w;
                            region.y1 = ny + h;
                        } else if (!note.empty()) {
                            say(note);
                        }
                    }
                }
                region.making = region.moving = false;
            }
            if (select_tool || region_tool || wand_tool) { /* the selected items and NPCs get an outline */
                int shown = 0;

                for (int i : sel_ui.sel.items) {
                    if (i < (int)map.items.size() && !map.items[(size_t)i].deleted && shown++ < 3000) {
                        view.markers.push_back({map.items[(size_t)i].x, map.items[(size_t)i].y, map.items[(size_t)i].x,
                                                map.items[(size_t)i].y, 90, 230, 255});
                    }
                }
                for (int i : sel_ui.sel.npcs) {
                    if (i < (int)map.npcs.size() && map.npcs[(size_t)i].on_map() && shown++ < 3000) {
                        view.markers.push_back({map.npcs[(size_t)i].x, map.npcs[(size_t)i].y, map.npcs[(size_t)i].x,
                                                map.npcs[(size_t)i].y, 90, 230, 255});
                    }
                }
                if (!stopped && !typing && !sel_ui.sel.empty() && !region.has &&
                    ImGui::IsKeyPressed(ImGuiKey_Escape, false) &&
                    !(picks && (item_ui.selected >= 0 || npc_ui.selected >= 0))) {
                    sel_ui.sel.clear();
                }
            }
            if (region_tool) { /* the outlines: the selection, the drag, what a paste would cover */
                if (region.making) {
                    view.markers.push_back({region.ax, region.ay, over_map ? view.hover_x : region.ax,
                                            over_map ? view.hover_y : region.ay, 0, 220, 255});
                } else if (region.has) {
                    const int dx = region.moving && over_map ? view.hover_x - region.ax : 0;
                    const int dy = region.moving && over_map ? view.hover_y - region.ay : 0;

                    if (region.moving && (dx || dy) && sel_ui.mask.tiles) { /* the rectangle's ground where it lands */
                        int n = 0;

                        for (const unsigned part : {(unsigned)PART_FLOOR, (unsigned)PART_FSPRITE}) {
                            for (int y = std::min(region.y0, region.y1); y <= std::max(region.y0, region.y1); y++) {
                                for (int x = std::min(region.x0, region.x1); x <= std::max(region.x0, region.x1); x++) {
                                    const Tile &from = map.at(x, y);
                                    const int sprite = part == PART_FLOOR ? from.sprite : from.fsprite;

                                    if ((sel_ui.mask.parts & part) && sprite && n++ < 4000 &&
                                        MapData::inside(x + dx, y + dy)) {
                                        view.ghosts.push_back({x + dx, y + dy, sprite});
                                    }
                                }
                            }
                        }
                    }

                    view.markers.push_back({region.x0 + dx, region.y0 + dy, region.x1 + dx, region.y1 + dy,
                                            region.moving ? (Uint8)80 : (Uint8)0, 220,
                                            region.moving ? (Uint8)80 : (Uint8)255});
                }
                if (region.pasting && over_map) {
                    view.markers.push_back({view.hover_x, view.hover_y, view.hover_x + region.clip.w - 1,
                                            view.hover_y + region.clip.h - 1, 80, 255, 80});
                }
            }
            if (over_map && paint_tool) { /* the outline of what the next click paints */
                const int n = brush.tool == Tool::Pencil ? std::clamp(brush.size, 1, 9) : 1;

                if (rect_x >= 0) {
                    view.markers.push_back({rect_x, rect_y, view.hover_x, view.hover_y, 255, 200, 0});
                } else {
                    view.markers.push_back({view.hover_x - (n - 1) / 2, view.hover_y - (n - 1) / 2,
                                            view.hover_x + n / 2, view.hover_y + n / 2, 255, 200, 0});
                }
            }
            if (portal_place) { /* the portal about to be made, standing where each click would put it */
                const PortalRecipe &recipe = PORTAL_RECIPES[portal_ui.recipe];

                if (portal_ui.second) {
                    view.ghosts.push_back(
                            {portal_ui.first_x, portal_ui.first_y, template_sprite(map, portal_ui.tmpl_a)});
                    view.markers.push_back(
                            {portal_ui.first_x, portal_ui.first_y, portal_ui.first_x, portal_ui.first_y, 80, 255, 80});
                }
                if (over_map) {
                    std::string why;
                    const bool ok = editor.can_place(-1, view.cursor_x, view.cursor_y, why);
                    const int sprite = portal_ui.second ? (recipe.driver_b ? template_sprite(map, portal_ui.tmpl_b) : 0)
                                                        : template_sprite(map, portal_ui.tmpl_a);

                    if (sprite) {
                        view.ghosts.push_back({view.cursor_x, view.cursor_y, sprite});
                    }
                    view.markers.push_back({view.cursor_x, view.cursor_y, view.cursor_x, view.cursor_y,
                                            (Uint8)(ok ? 80 : 255), (Uint8)(ok ? 255 : 60), 80});
                }
            }
            if (shrine_place &&
                over_map) { /* the room as it would stand, and its outline: green, or red when it cannot */
                const ShrineStamp room = shrine_stamp(shrine_ui.facing);
                const bool ok = shrine_ui.blocked.empty();

                shrine_ghosts(shrine_ui.facing, view.cursor_x, view.cursor_y, view);
                view.markers.push_back({view.cursor_x + room.x0, view.cursor_y + room.y0, view.cursor_x + room.x1,
                                        view.cursor_y + room.y1, (Uint8)(ok ? 80 : 255), (Uint8)(ok ? 255 : 60), 80});
            }
            if (pole_place && over_map) {
                std::string why;
                const bool ok = editor.can_place(-1, view.cursor_x, view.cursor_y, why);

                view.ghosts.push_back({view.cursor_x, view.cursor_y, POLE_SPRITE});
                view.markers.push_back({view.cursor_x, view.cursor_y, view.cursor_x, view.cursor_y,
                                        (Uint8)(ok ? 80 : 255), (Uint8)(ok ? 255 : 60), 80});
            }
            if (over_map && (spawner_ui.picking_slot >= 0 || loot_ui.picking_slot >= 0)) {
                view.markers.push_back({view.cursor_x, view.cursor_y, view.cursor_x, view.cursor_y, 255, 255, 0});
            }
            if (over_map && portal_ui.picking) { /* where the portal would lead */
                view.markers.push_back({view.cursor_x, view.cursor_y, view.cursor_x, view.cursor_y, 255, 255, 0});
            }
            if (over_map && alt_jump) { /* Alt+click jumps: an arrow next to the cursor says so */
                ImDrawList *front = ImGui::GetForegroundDrawList();
                const ImVec2 at(io.MousePos.x + 16, io.MousePos.y - 22);

                for (const ImVec2 d : {ImVec2(-1.5f, 0), ImVec2(1.5f, 0), ImVec2(0, -1.5f), ImVec2(0, 1.5f)}) {
                    front->AddText(ImGui::GetFont(), 26, ImVec2(at.x + d.x, at.y + d.y), IM_COL32(0, 0, 0, 255), ">>");
                }
                front->AddText(ImGui::GetFont(), 26, at, IM_COL32(120, 200, 255, 255), ">>");
            }
            if (over_map && (select_tool || region_tool || wand_tool) && (io.KeyShift || io.KeyCtrl)) {
                /* what the click will do to the selection, next to the cursor: Shift adds, Ctrl removes */
                const char *sign = io.KeyShift ? "+" : "-";
                const ImVec2 at(io.MousePos.x + 14, io.MousePos.y - 26);
                ImDrawList *front = ImGui::GetForegroundDrawList();
                const float size = 26;

                for (const ImVec2 d : {ImVec2(-1.5f, 0), ImVec2(1.5f, 0), ImVec2(0, -1.5f), ImVec2(0, 1.5f)}) {
                    front->AddText(ImGui::GetFont(), size, ImVec2(at.x + d.x, at.y + d.y), IM_COL32(0, 0, 0, 255),
                                   sign);
                }
                front->AddText(ImGui::GetFont(), size, at,
                               io.KeyShift ? IM_COL32(90, 255, 90, 255) : IM_COL32(255, 90, 90, 255), sign);
            }
            for (int index : editor.take_changed()) { /* the overview follows the edits */
                overview.update_tile(index % MAP_SIZE, index / MAP_SIZE);
            }
            if (editor.dirty() != was_dirty) {
                was_dirty = editor.dirty();
                SDL_SetWindowTitle(window, was_dirty ? "openMerc Studio *" : "openMerc Studio");
            }

            ImGui::Render();
            SDL_SetRenderDrawColor(renderer, 18, 18, 24, 255);
            SDL_RenderClear(renderer);
            const SDL_Rect clip = {(int)area.x, (int)area.y, (int)area.w, (int)area.h};

            SDL_SetRenderClipRect(renderer, &clip);
            if (on_map) {
                view.draw(renderer, area);
            }
            SDL_SetRenderClipRect(renderer, nullptr);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);

            frame++;
            if (!opt.screenshot.empty() && frame >= 6 && overview.done() && (opt.click_x < 0 || demo >= 12)) {
                SDL_Surface *shot = SDL_RenderReadPixels(renderer, nullptr);

                if (shot) {
                    SDL_SavePNG(shot, opt.screenshot.c_str());
                    SDL_DestroySurface(shot);
                    printf("wrote %s\n", opt.screenshot.c_str());
                }
                running = false;
            }
            SDL_RenderPresent(renderer);
        }
        overview.stop();
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
