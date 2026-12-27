/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/studio.h"

#include <algorithm>
#include "imgui.h"
#include "imgui_internal.h"
#include "app/colours.h"
#include "app/workspace_parts.h"
#include "edit/save_plan.h"
#include "world/area_names.h"
#include "world/words.h"
#include "world/npc_kinds.h"

namespace {

constexpr float RAIL = 68;     /* the workspace rail's width */
constexpr float MIN_MAP = 320; /* the map keeps at least this much between the panels */

constexpr ImGuiWindowFlags PANEL = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;

float menu_height()
{
    return ImGui::GetFrameHeight();
}

float status_height()
{
    return ImGui::GetFrameHeight() + 6;
}

/* a panel that fills `at`; its long sentences wrap instead of running off the edge */
template <class F> void panel(const char *id, const SDL_FRect &at, F contents)
{
    ImGui::SetNextWindowPos(ImVec2(at.x, at.y));
    ImGui::SetNextWindowSize(ImVec2(at.w, at.h));
    if (ImGui::Begin(id, nullptr, PANEL)) {
        ImGui::PushTextWrapPos(0.0f);
        contents();
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
}

bool pressed(ImGuiKey key, bool repeat = false)
{
    return ImGui::IsKeyPressed(key, repeat);
}

double seconds()
{
    return (double)SDL_GetTicks() / 1000;
}

/* a sign beside the cursor, for what a click with a held key does */
void cursor_sign(const char *sign, ImU32 colour)
{
    ImDrawList *front = ImGui::GetForegroundDrawList();
    const ImVec2 mouse = ImGui::GetIO().MousePos, at(mouse.x + 15, mouse.y - 24);

    for (const ImVec2 o : {ImVec2(-1.5f, 0), ImVec2(1.5f, 0), ImVec2(0, -1.5f), ImVec2(0, 1.5f)}) {
        front->AddText(ImGui::GetFont(), 26, ImVec2(at.x + o.x, at.y + o.y), IM_COL32(0, 0, 0, 255), sign);
    }
    front->AddText(ImGui::GetFont(), 26, at, colour, sign);
}

} // namespace

Studio::Studio(Desk &desk, const std::string &settings_path) : d(desk), settings_file(settings_path)
{
    if (!settings_file.empty()) { /* a picture asks no server: opening somebody's world is not its business */
        settings.server = d.project.content + "/../merc-server"; /* a checkout's own */
        settings.world = d.project.content + "/../run";
        settings = saved_settings = load_settings(settings_file, settings);
    }
    d.server.program = settings.server;
    d.server.world = settings.world;
}

void Studio::remember(const std::string &content, const std::string &gfx)
{
    if (!content.empty()) {
        settings.content = content; /* frame() writes them */
    }
    if (!gfx.empty()) {
        settings.gfx = gfx;
    }
}

bool Studio::on_map() const
{
    return workspace_info(d.workspace).uses_map;
}

SDL_FRect Studio::map_area() const
{
    const ImVec2 window = ImGui::GetIO().DisplaySize;

    return {RAIL + settings.left_panel, menu_height(), window.x - RAIL - settings.left_panel - settings.right_panel,
            window.y - menu_height() - status_height()};
}

Vec Studio::tile_on_screen(int x, int y) const
{
    const SDL_FRect area = map_area();

    return d.view.camera.to_screen(tile_centre(x, y), {area.x + area.w / 2, area.y + area.h / 2});
}

/* ---- asking before something is lost ---- */

void Studio::quit()
{
    ask(Ask::Quit);
}

void Studio::ask(Ask what)
{
    if (what != Ask::Restore && !d.editor.history.dirty()) {
        answer(what);
        return;
    }
    asked = what;
    open_question = true;
}

void Studio::answer(Ask what)
{
    if (what == Ask::Quit) {
        running = false;
    } else if (what == Ask::Reload) {
        d.reload();
    } else if (what == Ask::Restore) {
        d.restore();
    }
}

void Studio::unsaved_question()
{
    if (open_question) {
        ImGui::OpenPopup("Unsaved changes");
        open_question = false;
    }
    if (!ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    const auto close = [&](bool go_on) {
        const Ask what = asked;

        ImGui::CloseCurrentPopup();
        asked = Ask::Nothing;
        if (go_on) {
            answer(what);
        }
    };

    if (asked == Ask::Restore) {
        ImGui::Text("This restores the files of the last save from the backup\n(%s/.studio-backup) and reloads them. "
                    "Unsaved changes will be lost.",
                    d.project.content.c_str());
        if (ImGui::Button("Restore")) {
            close(true);
        }
    } else {
        const size_t files = d.editor.history.unsaved_files().size();

        ImGui::Text("%s unsaved changes.", (counted(files, "file") + (files == 1 ? " has" : " have")).c_str());
        if (ImGui::Button("Save")) {
            close(d.save() && !d.editor.history.dirty()); /* a quest that is not ready is held back: it would be lost */
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard")) {
            close(true);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        close(false);
    }
    ImGui::EndPopup();
}

/* ---- the menus ---- */

void Studio::check()
{
    d.picks.issues = check_map(d.map, &d.project.files);
}

void Studio::menus()
{
    ViewOptions &o = d.view.options;

    if (!ImGui::BeginMainMenuBar()) {
        return;
    }
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Save", "Ctrl+S", false, d.editor.history.dirty())) {
            d.save();
        }
        if (ImGui::MenuItem("Push to server", "Ctrl+P", false, !d.pushing())) {
            d.push();
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("Saves and makes the server load the files, even while people play.\nChanged NPCs come "
                              "back after ten seconds; doors and switches return to what the files say.\nWorld: %s",
                              d.server.world.c_str());
        }
        if (ImGui::MenuItem("Import sprites...")) {
            import_open = true;
        }
        if (ImGui::MenuItem("Unsaved changes...", nullptr, false, d.editor.history.dirty())) {
            open_unsaved = true;
        }
        if (ImGui::MenuItem("Reload from content")) {
            ask(Ask::Reload);
        }
        if (ImGui::MenuItem("Undo last save (from backup)", nullptr, false, backup_count(d.project.content) > 0)) {
            ask(Ask::Restore);
        }
        if (ImGui::MenuItem("Quit", "Ctrl+Q")) {
            quit();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, d.editor.history.can_undo())) {
            d.editor.history.undo();
        }
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, d.editor.history.can_redo())) {
            d.editor.history.redo();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Go to...", "Ctrl+F", false, on_map())) {
            go_to.want_open = true;
        }
        if (ImGui::MenuItem("Check map...")) {
            check();
            open_issues = true;
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("Minimap", nullptr, &minimap.shown);
        if (ImGui::MenuItem("Reload icons")) { /* after changing the pictures in icons/ */
            d.icons.load(d.renderer, d.icons.folder);
        }
        ImGui::MenuItem("Grid (zoom 1 and up)", "G", &o.grid);
        ImGui::MenuItem("Overview picture", nullptr, &o.force_overview);
        ImGui::MenuItem("Zone tint (Zones)", nullptr, &d.zone_tint);
        ImGui::MenuItem("Area names (Areas)", "N", &d.area_label);
        ImGui::MenuItem("Hide walls", "H", &o.hide_walls);
        ImGui::MenuItem("Transparent walls", "T", &o.transparent_walls);
        ImGui::MenuItem("Light radius", "O", &o.light_radius);
        ImGui::MenuItem("NPCs", "C", &o.show_npcs);
        ImGui::MenuItem("Background", nullptr, &o.show_floors);
        ImGui::MenuItem("Foreground", nullptr, &o.show_fsprites);
        ImGui::MenuItem("Decoration", nullptr, &o.show_decor);
        ImGui::MenuItem("Items", nullptr, &o.show_items);
        if (ImGui::MenuItem("Flag colours", "L")) {
            d.enter(Workspace::Flags);
        }
        if (ImGui::MenuItem("Go to town", "Home")) {
            d.view.centre_on(d.home_x, d.home_y);
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Workspace")) {
        for (int i = 0; i < WORKSPACES; i++) {
            const Workspace w = workspace_at(i);
            const int digit = workspace_key_digit(w);
            const std::string key = digit >= 0 ? "Ctrl+" + std::to_string(digit) : "";

            if (ImGui::MenuItem(workspace_info(w).name, key.c_str(), d.workspace == w) && d.workspace != w) {
                d.enter(w);
            }
        }
        ImGui::EndMenu();
    }
    ImGui::EndMainMenuBar();
}

/* ---- the keys ---- */

void Studio::keys()
{
    const ImGuiIO &io = ImGui::GetIO();
    const bool typing = io.WantTextInput;

    if (!typing && pressed(ImGuiKey_Escape)) {
        escape_key();
    }
    d.tools.hold = false;
    if (ImGui::GetTopMostPopupModal()) { /* a question or a wizard is open: the keys are not the map's */
        return;
    }
    if (io.KeyCtrl && pressed(ImGuiKey_Q)) {
        quit();
    }
    if (io.KeyCtrl && pressed(ImGuiKey_S) && d.editor.history.dirty()) {
        d.save();
    }
    if (io.KeyCtrl && pressed(ImGuiKey_P)) {
        d.push();
    }
    if (typing) {
        return;
    }
    if (pressed(ImGuiKey_Home)) {
        d.view.centre_on(d.home_x, d.home_y);
    }
    if (pressed(ImGuiKey_Delete)) {
        delete_key();
    }
    if (!io.KeyCtrl) {
        d.tools.hold = ImGui::IsKeyDown(ImGuiKey_Q);
        view_keys();
        return;
    }
    if (pressed(ImGuiKey_F) && on_map()) {
        go_to.want_open = true;
    }
    if (pressed(ImGuiKey_Z, true)) {
        io.KeyShift ? d.editor.history.redo() : d.editor.history.undo();
    }
    if (pressed(ImGuiKey_Y, true)) {
        d.editor.history.redo();
    }
    for (int i = 0; i < WORKSPACES; i++) {
        const int digit = workspace_key_digit((Workspace)i);

        if (digit >= 0 && pressed((ImGuiKey)(ImGuiKey_0 + digit)) && d.workspace != (Workspace)i) {
            d.enter((Workspace)i);
        }
    }
    clipboard_keys();
}

void Studio::view_keys()
{
    ViewOptions &o = d.view.options;
    const std::pair<ImGuiKey, bool *> toggles[] = {
            {ImGuiKey_H, &o.hide_walls}, {ImGuiKey_T, &o.transparent_walls}, {ImGuiKey_O, &o.light_radius},
            {ImGuiKey_C, &o.show_npcs},  {ImGuiKey_N, &d.area_label},        {ImGuiKey_G, &o.grid},
    };
    const std::pair<ImGuiKey, Tool> tools[] = {
            {ImGuiKey_M, Tool::Item},   {ImGuiKey_V, Tool::Select}, {ImGuiKey_X, Tool::Region},
            {ImGuiKey_B, Tool::Pencil}, {ImGuiKey_R, Tool::Rect},   {ImGuiKey_F, Tool::Fill},
            {ImGuiKey_I, Tool::Pick},   {ImGuiKey_W, Tool::Wand},   {ImGuiKey_A, Tool::Area},
    };

    for (const auto &[key, on] : toggles) {
        if (pressed(key)) {
            *on = !*on;
        }
    }
    if (pressed(ImGuiKey_L)) {
        d.enter(Workspace::Flags);
    }
    if (pressed(ImGuiKey_Tab) && !ImGui::GetIO().KeyShift && d.workspace == Workspace::Terrain) {
        d.set_world_layer((WorldLayer)(((int)d.world_layer + 1) % WORLD_LAYERS));
    }
    const std::tuple<ImGuiKey, int, int> arrows[] = {{ImGuiKey_LeftArrow, -1, 0},
                                                     {ImGuiKey_RightArrow, 1, 0},
                                                     {ImGuiKey_UpArrow, 0, -1},
                                                     {ImGuiKey_DownArrow, 0, 1}};

    for (const auto &[key, right, down] : arrows) { /* the chosen decorations, by a pixel; Shift: by eight */
        if (d.workspace == Workspace::Terrain && d.world_layer == WorldLayer::Decor && pressed(key, true)) {
            const int by = ImGui::GetIO().KeyShift ? 8 : 1;

            d.editor.nudge_decor(d.picks.selection.sel.tiles, right * by, down * by);
        }
    }
    for (const auto &[key, tool] : tools) {
        if (pressed(key) && workspace_has_tool(d.workspace, tool)) {
            d.editor.brush.tool = tool;
        }
    }
}

void Studio::delete_key()
{
    const Tool tool = d.tools.tool(d);
    std::string why;

    if (d.tools.picks(d) && d.picks.items.selected >= 0) {
        d.editor.delete_item(d.picks.items.selected);
    } else if (d.tools.picks(d) && d.picks.npcs.selected >= 0) {
        why = missed_note(d.map, {d.picks.npcs.selected});
        d.editor.move_npc(d.picks.npcs.selected, 0, 0, why); /* off the map: its kind stays */
        if (!why.empty()) {
            d.say(why);
        }
    } else if (d.workspace == Workspace::Move && tool == Tool::Region) {
        d.tools.region.erase(d);
    } else if (d.workspace == Workspace::Terrain && !d.picks.selection.sel.tiles.empty() &&
               (tool == Tool::Select || tool == Tool::Region)) { /* the tab's part of the selected tiles */
        d.editor.set_layer(d.picks.selection.sel, d.editor.brush.layer, 0);
    }
}

void Studio::clipboard_keys()
{
    ItemUi &items = d.picks.items;
    RegionTool &region = d.tools.region;

    if (pressed(ImGuiKey_D) && d.tools.picks(d) && items.selected >= 0) {
        std::string why;
        const int copy = d.editor.duplicate_item(items.selected, why);

        if (copy >= 0) {
            items.selected = copy;
        } else {
            d.say(why);
        }
    }
    if (d.workspace != Workspace::Move) {
        return;
    }
    if (pressed(ImGuiKey_C)) {
        region.copy(d);
    }
    if (pressed(ImGuiKey_X)) {
        region.cut(d);
    }
    if (pressed(ImGuiKey_V) && !region.clip.empty()) {
        d.editor.brush.tool = Tool::Region;
        region.pasting = true;
    }
}

/* an open menu, list or question first, then what is going on on the map */
void Studio::escape_key()
{
    const int popups = ImGui::GetCurrentContext()->OpenPopupStack.Size;

    if (popups == 0) {
        d.tools.escape(d);
        return;
    }
    if (ImGui::GetTopMostPopupModal()) {
        asked = Ask::Nothing; /* the same as Cancel */
    }
    ImGui::ClosePopupToLevel(popups - 1, true);
}

/* ---- the panels ---- */

void Studio::left_panel()
{
    const SDL_FRect area = map_area();
    ItemUi &items = d.picks.items;
    NpcUi &npcs = d.picks.npcs;
    const int item_armed = items.armed, npc_armed = npcs.armed;

    panel("##left", {RAIL, area.y, settings.left_panel, area.h}, [&] {
        if (toolbar(d.editor)) {
            d.save();
        }
        ImGui::Separator();
        tool_icons(d.editor, d.icons, d.workspace);
        ImGui::Separator();
        workspace_parts(d.workspace).left(d);
    });
    /* a template picked in the list goes onto the cursor, in place of the one that was there */
    if (items.armed != item_armed) {
        d.editor.brush.tool = Tool::Item;
        npcs.arm(-1);
    } else if (npcs.armed != npc_armed) {
        d.editor.brush.tool = Tool::Item;
        items.arm(-1);
    }
}

void Studio::right_panel()
{
    const SDL_FRect area = map_area();

    panel("##right", {area.x + area.w, area.y, settings.right_panel, area.h},
          [&] { workspace_parts(d.workspace).right(d); });
}

/* the panels' inner edges: drag to resize, double-click for the default width */
void Studio::grips()
{
    const SDL_FRect area = map_area();
    const ImGuiIO &io = ImGui::GetIO();
    const float grip = 6;
    bool any_active = false;
    const struct {
        const char *id;
        float x; /* where the edge is */
        float &width;
        float dragged, usual;
    } edges[] = {{"##grip_left", area.x, settings.left_panel, io.MousePos.x - RAIL, DEFAULT_LEFT_PANEL},
                 {"##grip_right", area.x + area.w, settings.right_panel, io.DisplaySize.x - io.MousePos.x,
                  DEFAULT_RIGHT_PANEL}};

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    for (const auto &edge : edges) {
        ImGui::SetNextWindowPos(ImVec2(edge.x - grip / 2, area.y));
        ImGui::SetNextWindowSize(ImVec2(grip, area.h));
        if (ImGui::Begin(edge.id, nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                 ImGuiWindowFlags_NoNav)) {
            ImGui::InvisibleButton("##grip", ImVec2(grip, area.h));
            const bool active = ImGui::IsItemActive();

            if (ImGui::IsItemHovered() || active) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                ImGui::GetWindowDrawList()->AddRect(ImVec2(edge.x - 1, area.y), ImVec2(edge.x + 1, area.y + area.h),
                                                    IM_COL32(120, 180, 255, active ? 255 : 130));
            }
            if (active) {
                edge.width = edge.dragged;
                any_active = true;
            }
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                edge.width = edge.usual;
            }
        }
        ImGui::End();
    }
    ImGui::PopStyleVar(3);
    settings.server = d.server.program;
    settings.world = d.server.world;
    if (!settings_file.empty() && !any_active && !ImGui::IsMouseDown(ImGuiMouseButton_Left) && !io.WantTextInput &&
        settings != saved_settings && save_settings(settings_file, settings)) {
        saved_settings = settings;
    }
}

void Studio::middle()
{
    const SDL_FRect area = map_area();

    if (on_map()) {
        minimap.draw(d.view, area);
        map_bar(d.workspace, d.view.options, d.zone_tint, d.area_label,
                mode_line(d.workspace, d.editor, d.map, d.picks.selection, d.picks.items, d.picks.npcs), area.x,
                area.y);
        tooltip();
    } else {
        panel("##tables", area, [&] { workspace_parts(d.workspace).middle(d); });
    }
}

void Studio::status_line()
{
    const ImVec2 window = ImGui::GetIO().DisplaySize;
    const MapView &view = d.view;

    ImGui::SetNextWindowPos(ImVec2(0, window.y - status_height()));
    ImGui::SetNextWindowSize(ImVec2(window.x, status_height()));
    if (ImGui::Begin("##status", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoBringToFrontOnFocus)) {
        if (view.hover_x >= 0) {
            const std::string where = area_names_at(d.map.areas, view.hover_x, view.hover_y);

            ImGui::Text("Tile %d, %d%s%s", view.hover_x, view.hover_y, where.empty() ? "" : " - ", where.c_str());
        } else {
            ImGui::TextUnformatted("Tile -");
        }
        ImGui::SameLine(0, 24);
        ImGui::Text("Zoom %.3g", view.camera.zoom);
        ImGui::SameLine(0, 24);
        ImGui::Text("%d chunks, %zu items, loaded in %.2f s", d.map.chunk_files, d.map.items.size(),
                    d.map.load_seconds);
        ImGui::SameLine(0, 24);
        if (d.overview.done()) {
            ImGui::TextUnformatted("Overview ready");
        } else {
            ImGui::Text("Overview %d%% (painting waits for it)", (int)(d.overview.progress() * 100));
        }
        ImGui::SameLine(0, 24);
        ImGui::Text("%.0f fps", fps);
        if (!d.message.empty() && seconds() < d.message_until) {
            ImGui::SameLine(0, 24);
            ImGui::TextColored(NOTE, "%s", d.message.c_str());
        }
    }
    ImGui::End();
}

/* hovering a tile for a moment tells what it holds */
void Studio::tooltip()
{
    const MapView &view = d.view;

    if (view.hover_x != tip_x || view.hover_y != tip_y) {
        tip_x = view.hover_x;
        tip_y = view.hover_y;
        tip_since = seconds();
    }
    if (!ImGui::GetIO().WantCaptureMouse && view.hover_x >= 0 && !view.grabbing && !d.editor.stroking() &&
        !ImGui::IsMouseDown(ImGuiMouseButton_Left) && seconds() - tip_since > 0.5) {
        tile_tooltip(d.map, view.hover_x, view.hover_y);
    }
}

/* ---- what opens over the rest ---- */

void Studio::issue_list()
{
    const std::vector<MapIssue> &issues = d.picks.issues;

    if (open_issues) {
        ImGui::OpenPopup("Map check");
        open_issues = false;
    }
    ImGui::SetNextWindowSize(ImVec2(620, 380), ImGuiCond_Appearing);
    if (!ImGui::BeginPopup("Map check")) {
        return;
    }
    if (issues.empty()) {
        ImGui::Text("No problems found.");
    } else {
        ImGui::Text("%s (click one to go there)", counted(issues.size(), "problem").c_str());
    }
    ImGui::Separator();
    ImGui::BeginChild("##issues", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()));
    for (size_t i = 0; i < issues.size(); i++) {
        ImGui::PushID((int)i);
        if (ImGui::Selectable(issues[i].text.c_str()) && issues[i].x >= 0) {
            d.view.centre_on(issues[i].x, issues[i].y);
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    if (ImGui::Button("Check again")) {
        check();
    }
    ImGui::SameLine();
    if (ImGui::Button("Close")) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Studio::unsaved_list()
{
    if (open_unsaved) {
        ImGui::OpenPopup("Unsaved changes list");
        open_unsaved = false;
    }
    ImGui::SetNextWindowSize(ImVec2(480, 360), ImGuiCond_Appearing);
    if (!ImGui::BeginPopup("Unsaved changes list")) {
        return;
    }
    const std::vector<std::string> unsaved = d.editor.history.unsaved_files();

    ImGui::Text("Saving writes %s", counted(unsaved.size(), "file").c_str());
    ImGui::Separator();
    ImGui::BeginChild("##unsavedfiles", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()));
    for (const std::string &f : unsaved) {
        ImGui::TextUnformatted(f.c_str());
    }
    ImGui::EndChild();
    if (ImGui::Button("Save now")) {
        d.save();
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Close")) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Studio::go_to_popup()
{
    GotoHit found;

    if (!goto_popup(go_to, d.map, found)) {
        return;
    }
    d.view.centre_on(found.x, found.y);
    if (found.kind == GotoHit::Kind::Item) {
        const bool here = workspace_takes_item(d.workspace, d.map.items[(size_t)found.index].table);

        d.picks.items.selected = here ? found.index : -1;
        d.picks.npcs.selected = -1;
    } else if (found.kind == GotoHit::Kind::Npc) {
        d.picks.npcs.selected = found.index;
        d.picks.items.selected = -1;
    } else if (found.kind == GotoHit::Kind::Area) {
        d.picks.areas.selected = found.index;
    }
}

void Studio::context_menu()
{
    const ImGuiIO &io = ImGui::GetIO();
    Picks &p = d.picks;
    MenuJump jump;

    if (!io.WantCaptureMouse && d.view.hover_x >= 0 && d.overview.done() &&
        ImGui::IsMouseReleased(ImGuiMouseButton_Right) &&
        io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < 16) { /* a right click that did not pan */
        p.menu = map_menu_at(d.map, d.view.hover_x, d.view.hover_y);
        ImGui::OpenPopup("map_menu");
    }
    const std::string told =
            map_menu("map_menu", p.menu, d.editor, d.map, d.workspace, p.items, p.npcs, p.selection, p.areas, jump);

    if (!told.empty()) {
        d.say(told);
    }
    if (!jump.go || *jump.go == d.workspace) {
        return;
    }
    if (*jump.go == Workspace::Terrain && jump.terrain_tab >= 0) {
        d.paint_with((WorldLayer)jump.terrain_tab, jump.terrain_sprite);
    } else {
        d.enter(*jump.go);
    }
    if (!jump.route.empty()) { /* only the kind of thing that workspace edits comes along */
        p.selection.sel = jump.route;
    }
}

/* ---- the map ---- */

Mouse Studio::mouse() const
{
    const ImGuiIO &io = ImGui::GetIO();
    const MapView &view = d.view;
    Mouse m;

    m.free = !io.WantCaptureMouse || view.edge_scrolling;
    m.over = m.free && view.hover_x >= 0;
    m.ready = d.overview.done() && !view.grabbing;
    m.pressed = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    m.down = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    m.shift = io.KeyShift;
    m.ctrl = io.KeyCtrl;
    m.alt = io.KeyAlt;
    m.x = view.hover_x;
    m.y = view.hover_y;
    m.cx = view.cursor_x;
    m.cy = view.cursor_y;
    m.screen_x = io.MousePos.x;
    m.screen_y = io.MousePos.y;
    m.found = view.found;
    return m;
}

void Studio::map(float dt)
{
    MapView &view = d.view;
    const SDL_FRect area = map_area();
    const Tool tool = d.tools.tool(d);
    const bool selects = tool == Tool::Select || tool == Tool::Region || tool == Tool::Wand;
    const WorkspaceParts &parts = workspace_parts(d.workspace);

    /* flags, zones and area names show only in their own workspace */
    view.options.flag_mask = d.workspace == Workspace::Flags ? d.flags_shown : 0;
    view.options.zone_overlay = d.workspace == Workspace::Zones && d.zone_tint;
    view.options.area_names = d.workspace == Workspace::Areas && d.area_label;
    view.selected_area = d.workspace == Workspace::Areas ? d.picks.areas.selected : -1;
    /* the clicked tile's box and panel are the Terrain Builder's; the others show their own selection */
    view.select_on_click = tool == Tool::Select && d.workspace == Workspace::Terrain;
    if (d.workspace != Workspace::Terrain) {
        view.selected_x = view.selected_y = -1;
    }
    /* Select and Place take the object's own tile, the rectangle and the wand only light it up (their corners are the
       tile under the cursor); the paint tools point at the tile */
    view.snap_to_object = tool == Tool::Select || tool == Tool::Item;
    view.targets = d.workspace == Workspace::Areas || d.tools.dragging() ? Targets{}
                   : selects || tool == Tool::Item                       ? workspace_targets(d)
                                                                         : Targets{false, false, false, true};
    view.edge_drag = d.tools.stretching();
    view.update(area, !ImGui::GetIO().WantCaptureMouse, dt);

    view.tags.clear();
    view.wires.clear();
    view.rings.clear();
    if (parts.overlay) {
        parts.overlay(d);
    }
    view.draw_area_names(area);
    view.draw_tags(area);
    view.draw_wires(area);

    const Mouse m = mouse();

    view.markers.clear();
    view.ghosts.clear();
    if (m.pressed) {
        d.tools.press(d, m);
    }
    d.tools.step(d, m);
    d.tools.show(d, m);
    if (m.over && d.workspace == Workspace::Portals && m.alt && !d.picks.items.pick.active()) {
        cursor_sign(">>", IM_COL32(120, 200, 255, 255));   /* the click jumps */
    } else if (m.over && selects && (m.shift || m.ctrl)) { /* the click adds to the selection, or takes away */
        cursor_sign(m.shift ? "+" : "-", m.shift ? IM_COL32(90, 255, 90, 255) : IM_COL32(255, 90, 90, 255));
    }
}

void Studio::frame(float dt)
{
    const ImVec2 window = ImGui::GetIO().DisplaySize;
    const float room = window.x - RAIL - MIN_MAP;

    fps = fps * 0.9 + (dt > 0 ? 1.0 / dt : 0) * 0.1;
    /* the panels fit the window: each between its smallest and 45% of it, the map keeps its room */
    settings.left_panel = std::clamp(settings.left_panel, MIN_LEFT_PANEL,
                                     std::max(MIN_LEFT_PANEL, std::min(0.45f * window.x, room - MIN_RIGHT_PANEL)));
    settings.right_panel =
            std::clamp(settings.right_panel, MIN_RIGHT_PANEL,
                       std::max(MIN_RIGHT_PANEL, std::min(0.45f * window.x, room - settings.left_panel)));

    d.server_answers();
    d.follow_art();
    menus();
    keys();
    if (Workspace chosen = d.workspace; workspace_rail(chosen, map_area().h, d.icons)) {
        d.enter(chosen);
    }
    left_panel();
    right_panel();
    grips();
    middle();
    status_line();
    unsaved_question();
    if (on_map()) {
        map(dt);
        context_menu();
        go_to_popup();
    }
    issue_list();
    unsaved_list();
    if (const int made = import_window(d.picks.items.choice, import_open); made > 0) {
        d.say("Sprite " + std::to_string(made) + " imported");
    }
    for (int index : d.editor.history.take_changed()) { /* the overview follows the edits */
        d.overview.update_tile(index % MAP_SIZE, index / MAP_SIZE);
    }
}
