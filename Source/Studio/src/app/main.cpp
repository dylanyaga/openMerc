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
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "app/item_panel.h"
#include "app/panels.h"
#include "edit/editor.h"
#include "gfx/sprite_store.h"
#include "world/chunk_writer.h"
#include "view/map_view.h"
#include "world/area_names.h"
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
    int brush_sprite = -1, brush_size = 1;
    std::string tool, layer; /* --tool pencil|rect --layer flags|floor|object: for pictures */
};

void usage()
{
    fprintf(stderr, "usage: openmerc-studio [--content DIR] [--gfx DIR] [--at X,Y] [--zoom Z]\n"
                    "                       [--screenshot FILE.png]\n"
                    "  --content DIR  the server's content folder (default: Server/content of this checkout)\n"
                    "  --gfx DIR      the converted graphics (default: Resources/Graphics/Converted)\n");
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
        } else if (a == "--demo-click" && more) {
            if (sscanf(argv[++i], "%d,%d", &o.click_x, &o.click_y) != 2) {
                return false;
            }
        } else if (a == "--sprite" && more) {
            o.brush_sprite = atoi(argv[++i]);
        } else if (a == "--size" && more) {
            o.brush_size = atoi(argv[++i]);
        } else if (a == "--tool" && more) {
            o.tool = argv[++i];
        } else if (a == "--layer" && more) {
            o.layer = argv[++i];
        } else if (a == "--overlay") {
            o.overlay = true;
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
        if (z.second.find("Aston") != std::string::npos) {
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
        opt.gfx = find_folder("../../../../Resources/Graphics/Converted", "../../Resources/Graphics/Converted");
    }

    MapData map;
    SpriteFiles files;
    std::string err;

    if (!files.scan(opt.gfx, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    printf("loading %s ...\n", opt.content.c_str());
    if (!map.load(opt.content, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    printf("%d map chunks, %zu placed items, %zu zones in %.2f s; %d sprite files\n", map.chunk_files, map.items.size(),
           map.zones.size(), map.load_seconds, files.count());

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window *window =
            SDL_CreateWindow("openMerc Studio", 1600, 900, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;

    if (!renderer) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetAppMetadata("openMerc Studio", "0.1", "openmerc-studio");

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
        int drag_item = -1; /* the item being dragged with the Items tool */
        int home_x, home_y;

        overview.start(map, files);
        sprite_usage(map, panels.floors, panels.objects);
        panels.all = files.all();
        home_tile(map, home_x, home_y);
        view.options.grid = opt.grid;
        view.options.zone_overlay = opt.zones;
        view.options.area_names = opt.areas;
        view.options.hide_walls = opt.hide_walls;
        view.options.light_radius = opt.light;
        view.options.transparent_walls = opt.transparent;
        uint32_t user_mask =
                opt.flag_mask |
                (opt.overlay ? 1u : 0); /* the flags the user shows; painting flags shows its flag on top */
        bool flags_open = false, show_open = true;
        view.camera.zoom = opt.zoom;
        view.centre_on(opt.at_x >= 0 ? opt.at_x : home_x, opt.at_y >= 0 ? opt.at_y : home_y);
        if (!opt.tool.empty()) { /* --tool and --layer: for pictures */
            editor.brush.tool = opt.tool == "pencil" ? Tool::Pencil : opt.tool == "item" ? Tool::Item : Tool::Rect;
            editor.brush.layer = opt.layer == "floor"    ? Layer::Floor
                                 : opt.layer == "object" ? Layer::Object
                                                         : Layer::Flags;
            panels.picker_open = false;
            if (opt.brush_sprite >= 0) {
                editor.brush.sprite = opt.brush_sprite;
            }
            editor.brush.size = opt.brush_size;
        }

        enum class Pending {
            None,
            Quit,
            Reload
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
        auto say = [&](const std::string &text) {
            message = text;
            message_until = (double)SDL_GetTicks() / 1000 + 6;
        };
        auto save = [&]() {
            int written = 0;

            if (editor.save(opt.content, err, written)) {
                say("saved " + std::to_string(written) + " chunk files");
                return true;
            }
            say("save failed: " + err);
            return false;
        };
        auto reload = [&]() {
            MapData fresh;

            if (fresh.load(opt.content, err)) {
                overview.stop();
                map = std::move(fresh);
                editor.reset();
                item_ui = ItemUi();
                drag_item = -1;
                overview.start(map, files);
                sprite_usage(map, panels.floors, panels.objects);
                say("reloaded");
            } else {
                say(err);
            }
        };
        /* quit or reload: asks first when there are unsaved changes */
        auto request = [&](Pending what) {
            if (!editor.dirty()) {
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
                                                     {io_width / 2, (float)19 + (io_height - 19 - 25) / 2});

                ImGui::GetIO().AddMousePosEvent((float)at.x, (float)at.y);
                if (demo >= 4) {
                    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, demo == 4);
                }
            }
            ImGui::NewFrame();

            ImGuiIO &io = ImGui::GetIO();
            const float menu_h = ImGui::GetFrameHeight(), bar_h = ImGui::GetFrameHeight() + 6;
            Brush &brush = editor.brush;
            const bool typing = io.WantTextInput;

            if (quit_asked) {
                request(Pending::Quit);
            }
            if (ImGui::BeginMainMenuBar()) {
                if (ImGui::BeginMenu("File")) {
                    if (ImGui::MenuItem("Save", "Ctrl+S", false, editor.dirty())) {
                        save();
                    }
                    if (ImGui::MenuItem("Reload from content")) {
                        request(Pending::Reload);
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
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("View")) {
                    ImGui::MenuItem("Grid (zoom 1 and up)", nullptr, &view.options.grid);
                    ImGui::MenuItem("Overview picture", nullptr, &view.options.force_overview);
                    ImGui::MenuItem("Zones", nullptr, &view.options.zone_overlay);
                    ImGui::MenuItem("Area names", "N", &view.options.area_names);
                    ImGui::MenuItem("Show window", nullptr, &show_open);
                    ImGui::MenuItem("Hide walls", "H", &view.options.hide_walls);
                    ImGui::MenuItem("Transparent walls", "T", &view.options.transparent_walls);
                    ImGui::MenuItem("Light radius", "O", &view.options.light_radius);
                    ImGui::MenuItem("NPCs", "C", &view.options.show_npcs);
                    ImGui::MenuItem("Floors", nullptr, &view.options.show_floors);
                    ImGui::MenuItem("Walls and objects", nullptr, &view.options.show_objects);
                    ImGui::MenuItem("Items", nullptr, &view.options.show_items);
                    ImGui::MenuItem("Flags window", "L", &flags_open);
                    ImGui::MenuItem("Sprite picker", nullptr, &panels.picker_open);
                    if (ImGui::MenuItem("Go to the town", "Home")) {
                        view.centre_on(home_x, home_y);
                    }
                    ImGui::EndMenu();
                }
                ImGui::EndMainMenuBar();
            }

            /* keys */
            if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Q, false)) {
                request(Pending::Quit);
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
                        view.options.area_names = !view.options.area_names;
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_L, false)) {
                        flags_open = !flags_open;
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_G, false)) {
                        view.options.grid = !view.options.grid;
                    }
                }
                if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
                    view.centre_on(home_x, home_y);
                }
                if (!io.KeyCtrl) {
                    const struct {
                        ImGuiKey key;
                        Tool tool;
                    } keys[] = {{ImGuiKey_M, Tool::Item}, {ImGuiKey_V, Tool::Select}, {ImGuiKey_B, Tool::Pencil},
                                {ImGuiKey_R, Tool::Rect}, {ImGuiKey_F, Tool::Fill},   {ImGuiKey_I, Tool::Pick}};

                    for (const auto &k : keys) {
                        if (ImGui::IsKeyPressed(k.key, false)) {
                            brush.tool = k.tool;
                        }
                    }
                }
            }

            const bool item_tool = brush.tool == Tool::Item;
            const bool paint_tool = brush.tool != Tool::Select && !item_tool;

            if (!typing && item_tool && item_ui.selected >= 0) {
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
            if (!typing && item_tool && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                item_ui.armed = -1;
                item_ui.selected = -1;
            }
            const SDL_FRect area = {0, menu_h, io.DisplaySize.x, io.DisplaySize.y - menu_h - bar_h};

            ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 290, menu_h + 8), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(280, 330), ImGuiCond_FirstUseEver);
            if (ImGui::Begin("Tile")) {
                const bool hovering = view.hover_x >= 0;

                tile_panel(map, store, hovering ? view.hover_x : view.selected_x,
                           hovering ? view.hover_y : view.selected_y);
            }
            ImGui::End();

            ImGui::SetNextWindowPos(ImVec2(10, menu_h + 8), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(260, 400), ImGuiCond_FirstUseEver);
            bool save_pressed = false;

            if (ImGui::Begin("Tools")) {
                save_pressed = tool_panel(editor, map, store, panels);
            }
            ImGui::End();
            if (save_pressed) {
                save();
            }
            sprite_picker(editor, store, panels);
            if (item_tool) {
                ImGui::SetNextWindowPos(ImVec2(10, menu_h + 420), ImGuiCond_FirstUseEver);
                ImGui::SetNextWindowSize(ImVec2(340, 380), ImGuiCond_FirstUseEver);
                if (ImGui::Begin("Item")) {
                    const ItemPanelResult r = item_panel(editor, map, store, item_ui);

                    if (!r.message.empty()) {
                        say(r.message);
                    }
                    if (r.centre && item_ui.selected >= 0) {
                        view.centre_on(map.items[(size_t)item_ui.selected].x, map.items[(size_t)item_ui.selected].y);
                    }
                }
                ImGui::End();
            }
            const int armed_before = item_ui.armed;

            template_picker(map, item_ui);
            if (item_ui.armed != armed_before) {
                brush.tool = Tool::Item;
            }

            ImGui::SetNextWindowPos(ImVec2(0, io.DisplaySize.y - bar_h));
            ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, bar_h));
            if (ImGui::Begin("##status", nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus)) {
                if (view.hover_x >= 0) {
                    const std::string where = area_names_at(view.hover_x, view.hover_y);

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
                    ImGui::TextColored(ImVec4(1, 0.85f, 0.4f, 1), "%s", message.c_str());
                }
            }
            ImGui::End();

            /* the unsaved-changes question */
            if (open_question) {
                ImGui::OpenPopup("Unsaved changes");
                open_question = false;
            }
            if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::Text("%d chunk files have changes that are not saved.", editor.dirty_chunks());
                auto done_with = [&](bool saved_or_discarded) {
                    ImGui::CloseCurrentPopup();
                    if (saved_or_discarded) {
                        if (pending == Pending::Quit) {
                            running = false;
                        } else if (pending == Pending::Reload) {
                            reload();
                        }
                    }
                    pending = Pending::None;
                };

                if (ImGui::Button("Save")) {
                    done_with(save());
                }
                ImGui::SameLine();
                if (ImGui::Button("Discard")) {
                    done_with(true);
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) {
                    done_with(false);
                }
                ImGui::EndPopup();
            }

            /* the map: what the view shows and what the mouse paints */
            view.options.flag_mask = user_mask;
            if (paint_tool && brush.layer == Layer::Flags) {
                view.options.flag_mask |= 1u << brush.flag_bit;
            }
            show_window(show_open, view.options, flags_open);
            flags_window(flags_open, user_mask);
            view.select_on_click = brush.tool == Tool::Select;
            view.update(area, !io.WantCaptureMouse, dt);
            view.draw_area_names(area);
            view.markers.clear();

            const bool can_paint = overview.done() && !view.grabbing;
            const bool over_map = !io.WantCaptureMouse && view.hover_x >= 0;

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
                        brush.tool = Tool::Pencil;
                    }
                    break;
                case Tool::Select:
                case Tool::Region:
                case Tool::Item:
                    break;
                }
            }
            if (drag_item >= 0 && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) { /* the drop */
                const PlacedItem &d = map.items[(size_t)drag_item];

                if (over_map && can_paint && (view.hover_x != d.x || view.hover_y != d.y) &&
                    !editor.move_item(drag_item, view.hover_x, view.hover_y, err)) {
                    say(err);
                }
                drag_item = -1;
            }
            if (item_tool && can_paint && over_map && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                const int at = map.item_at(view.hover_x, view.hover_y);

                if (at >= 0) {
                    item_ui.selected = at;
                    drag_item = at;
                } else if (item_ui.armed >= 0) {
                    const int made = editor.add_item(item_ui.armed, view.hover_x, view.hover_y, err);

                    if (made >= 0) {
                        item_ui.selected = made;
                    } else {
                        say(err);
                    }
                } else {
                    item_ui.selected = -1;
                }
            }
            if (item_tool) { /* the selected item, the item being dragged, the armed template */
                if (item_ui.selected >= 0 && !map.items[(size_t)item_ui.selected].deleted) {
                    const PlacedItem &sel = map.items[(size_t)item_ui.selected];

                    view.markers.push_back({sel.x, sel.y, sel.x, sel.y, 0, 220, 255});
                }
                if (over_map && (drag_item >= 0 || item_ui.armed >= 0)) {
                    std::string ignored;
                    const bool ok = editor.can_place(drag_item, view.hover_x, view.hover_y, ignored);

                    view.markers.push_back({view.hover_x, view.hover_y, view.hover_x, view.hover_y,
                                            (Uint8)(ok ? 80 : 255), (Uint8)(ok ? 255 : 60), 80});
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
            view.draw(renderer, area);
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
