/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/desk.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include "Common/sprite_change.h"
#include "app/open_folder.h"
#include "edit/content_rename.h"
#include "edit/save_plan.h"
#include "gfx/art_import.h"
#include "world/chunk_writer.h"
#include "world/content_check.h"
#include "world/words.h"
#include "world/sprite_names.h"

namespace {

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

double seconds()
{
    return (double)SDL_GetTicks() / 1000;
}

} // namespace

Desk::Desk(Project &p, SDL_Window *w, SDL_Renderer *r)
    : project(p), map(p.map), window(w), renderer(r), store(r, p.files), view(map, store, overview), editor(map)
{
    editor.sprites = &p.files.sprites();
    panels.selection = &picks.selection.sel;
    panels.art = &project.art;
    view.selected_tiles = &picks.selection.sel.tiles;
    view.options = workspace_info(workspace).view; /* one set of view toggles for every workspace */
    picks = fresh_picks();
    read_map();
    home_tile(map, home_x, home_y);
    view.centre_on(home_x, home_y);
    enter(workspace);
}

Desk::~Desk()
{
    overview.stop();
}

void Desk::read_map()
{
    overview.start(map, project.files);
    sprite_usage(map, panels.floors, panels.fsprites, panels.decors);
    sprite_names().build(map, project.art);
    panels.shelf.note_uses(map);
    panels.shelf.read(project.files.sprites(), sprite_names());
}

Picks Desk::fresh_picks()
{
    Picks p;

    /* the item form's sprite chooser: it can import a PNG as a new sprite, which then shows up everywhere */
    p.items.choice = {&store, &panels.shelf, &project.files, window, renderer, &chooser, &map, &project.art};
    return p;
}

/* the sprites that have another picture now: they were drawn to the end of the last frame */
void Desk::take_pictures()
{
    const std::vector<int> others = project.files.take_others();

    if (others.empty()) {
        return;
    }
    for (const int nr : others) {
        store.forget(nr);
        view.forget_sprite(nr);
        overview.forget_sprite(nr);
    }
    const int chosen = art.selected >= 0 && art.selected < (int)project.art.entries.size()
                               ? project.art.entries[(size_t)art.selected].first()
                               : 0;

    project.art.read(project.files.sprites()); /* a picker may have added one */
    for (size_t i = 0; i < project.art.entries.size(); i++) {
        const Art &a = project.art.entries[i];

        if (a.kind == ArtKind::Character) {
            sprite_names().name(a.first(), a.name);
        }
        if (a.first() == chosen) {
            art.selected = (int)i;
        }
    }
    panels.shelf.read(project.files.sprites(), sprite_names());
}

/* whether it has, and is done */
bool Desk::another_program_changed_art()
{
    const bool here = window && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS);

    every_file |= here && !was_here;
    was_here = here;
    if (seconds() < look_again && !every_file) {
        return false;
    }
    if (!project.files.changed(every_file)) {
        look_again = seconds() + 1;
        every_file = false;
        return false;
    }
    if (!project.files.quiet()) {
        look_again = seconds() + 0.3;
        return false;
    }
    every_file = false;
    return true;
}

void Desk::follow_art()
{
    if (!overview.done()) { /* it is told of new pictures once it is done */
        return;
    }
    take_pictures();
    if (!another_program_changed_art()) {
        return;
    }
    const ArtLibrary before = project.art;
    std::string err, added;

    if (!project.load_art(err)) {
        project.files.known();
        say("Another program changed the art, but it could not be reloaded: " + err, 14);
        return;
    }
    const std::vector<Art> now = project.art.entries;
    const auto is_in = [](const std::vector<Art> &in, int first) {
        return std::ranges::any_of(in, [first](const Art &a) { return a.first() == first; });
    };

    for (const Art &a : now) {
        if (!is_in(before.entries, a.first())) {
            added += (added.empty() ? "" : ", ") + a.name;
        }
    }
    const int chosen = art.selected >= 0 && art.selected < (int)before.entries.size()
                               ? before.entries[(size_t)art.selected].first()
                               : 0;
    const auto at = std::ranges::find_if(now, [chosen](const Art &a) { return a.first() == chosen; });
    const bool is_other = !(now == before.entries) || project.files.has_others();

    art.selected = at == now.end() ? -1 : (int)(at - now.begin());
    art.name_for = -1;
    take_pictures();
    if (is_other) {
        say(added.empty() ? "Another program changed the art" : "New art: " + added);
    }
}

bool Desk::rename_art(const Art &a, const std::string &typed, std::string &err)
{
    const std::string from = a.sprite;
    std::string to;

    if (!new_art_name(a, typed, to, err)) {
        return false;
    }
    const auto rename = [&](std::string &why) {
        return ::rename_art(project.files, project.art, a, typed, why);
    };

    if (to == from) {
        return rename(err);
    }
    if (!rename_in_content(project.content, from, to, rename, err)) {
        return false;
    }
    for (SpecialArmor &armor : map.tables.special_armor) { /* the only name that is one in memory too */
        if (is_picture_of(armor.sprite, from)) {
            armor.sprite = to + armor.sprite.substr(from.size());
        }
    }
    panels.shelf.read(project.files.sprites(), sprite_names());
    return true;
}

ArtEnv Desk::art_env()
{
    ArtEnv env;

    /* the ground and the character the preview shows come from the game */
    env.wizard = {&project.files, &project.art, window, renderer, {}};
    env.wizard.scene.ground = store.get(map.at(home_x, home_y).sprite);
    for (const Npc &n : map.npcs) {
        if (n.sprite && project.files.has_file(n.sprite + 8)) { /* standing, facing down */
            env.wizard.scene.person = store.get(n.sprite + 8);
            break;
        }
    }
    env.store = &store;
    env.map = &map;
    env.unsaved = editor.history.dirty();
    env.rename = [this](const Art &a, const std::string &typed, std::string &err) {
        return rename_art(a, typed, err);
    };
    env.open_folder = [this](const std::string &folder) {
        if (!open_url(folder_url(folder).c_str())) {
            say(folder + " cannot be opened: " + SDL_GetError());
        }
    };
    return env;
}

void Desk::say(const std::string &text, double longer)
{
    message = text;
    message_until = seconds() + 6 + longer;
}

void Desk::greet()
{
    std::string first = server_warning(running_servers());

    for (const std::string &warning : project.warnings) {
        first += (first.empty() ? "" : "; ") + warning;
    }
    if (!first.empty()) {
        say(first, 14);
    }
}

void Desk::enter(Workspace to)
{
    const bool keep_tiles = workspace_works_on_tiles(workspace) && workspace_works_on_tiles(to);
    const WorkspaceInfo &info = workspace_info(to);
    Brush &brush = editor.brush;
    ItemUi &items = picks.items;
    SelectUi &selection = picks.selection;

    workspace = to;
    tools.cancel_all(*this);
    items.pick = {};
    brush.tool = workspace_tool(to, brush.tool);
    if ((to == Workspace::Poles || to == Workspace::Shrines) && brush.tool == Tool::Item) {
        brush.tool = Tool::Select; /* a new pole or shrine is started on purpose */
    }
    brush.layer = workspace_layer(to, brush.layer);
    selection.mask = info.mask;
    if (to == Workspace::Terrain) {
        set_world_layer(world_layer);
    }
    if (!keep_tiles) {
        selection.sel.clear();
    } else if (to != Workspace::Move) { /* only Move works on items and NPCs together with tiles */
        selection.sel.items.clear();
        selection.sel.npcs.clear();
    }
    /* the family of placed items the workspace edits: its lists, clicks, hover and rectangles skip the others */
    const bool with_items = workspace_edits_items(to);

    items.family = info.family;
    selection.mask.item_family = with_items ? (int)info.family : -1;
    view.item_family = selection.mask.item_family;
    if (items.selected >= 0 && !workspace_takes_item(to, map.items[(size_t)items.selected].table)) {
        items.selected = -1;
    }
    if (!with_items || (items.armed >= 0 && !workspace_takes_item(to, map.item_templates[(size_t)items.armed].table))) {
        items.arm(-1);
    }
    if (to != Workspace::Npcs) {
        picks.npcs.arm(-1);
    }
}

void Desk::set_world_layer(WorldLayer layer)
{
    world_layer = layer;
    if (workspace != Workspace::Terrain) {
        return;
    }
    /* the tab decides what the brush paints and what a selection takes; what is selected stays */
    editor.brush.layer = brush_layer(layer);
    editor.brush.use_layer(editor.brush.layer);
    picks.selection.mask.parts = tile_part(editor.brush.layer);
}

void Desk::paint_with(WorldLayer layer, int sprite)
{
    if (workspace != Workspace::Terrain) {
        enter(Workspace::Terrain);
    }
    set_world_layer(layer);
    editor.brush.use_sprite(sprite);
    editor.brush.tool = Tool::Pencil;
    panels.scroll_to = sprite;
}

bool Desk::save()
{
    int written = 0;
    std::string err;

    if (!editor.history.save(project.content, project.ids(), err, written)) {
        say("Cannot save: " + err);
        return false;
    }
    const std::string server_running = server_warning(running_servers());

    const std::string &held = editor.history.held_back();

    say("Saved " + counted((size_t)written, "file") + (held.empty() ? "" : "; not saved: " + held) +
                (server_running.empty() ? "" : "; " + server_running),
        held.empty() && server_running.empty() ? 0 : 12);
    return true;
}

void Desk::push()
{
    const std::vector<std::string> program = ServerTool::words(server.program);

    if (push_under_way) {
        return;
    }
    if (program.empty()) {
        say("No server is set. Set one in the Players workspace, under Server.", 6);
        return;
    }
    if (std::filesystem::path(program[0]).filename() == "ssh") {
        say("The server is on another machine, which does not have these files. Copy the content folder there and run "
            "merc-server load-content.",
            12);
        return;
    }
    if (editor.history.dirty()) {
        if (!save()) {
            return;
        }
        if (!editor.history.held_back().empty()) {
            say("Not pushed: the server would refuse " + editor.history.held_back(), 12);
            return;
        }
    }
    push_under_way = true;
    server.ask({"load-content", std::filesystem::absolute(project.content).lexically_normal().string(), "--yes"});
    say("Pushing content to the server...", 60);
}

void Desk::pushed(const ServerAnswer &a)
{
    push_under_way = false;
    if (a.status != 0) {
        say("Not pushed: " + a.text, 14);
    } else if (a.text.rfind("Loaded ", 0) != 0) { /* a server from before it could says it knows no such command */
        say("Not pushed: the running server does not know this command. If it is an older version, restart it. Its "
            "answer: " +
                    a.text,
            14);
    } else {
        say("Pushed to the server: " + what_was_loaded(a.text), 8);
    }
}

void Desk::server_answers()
{
    ServerAnswer a;

    if (!server.answered(a)) {
        return;
    }
    if (a.asked[0] == "load-content") {
        pushed(a);
    } else {
        player_answer(map, project.ids(), players, server, a);
    }
}

bool Desk::reload()
{
    MapData fresh;
    std::string err;

    if (!fresh.load(project.content, project.ids(), err)) {
        say(err);
        return false;
    }
    overview.stop();
    map = std::move(fresh);
    editor.reset();
    picks = fresh_picks();
    tools = MapTools();
    view.selected_x = view.selected_y = -1;
    view.selected_area = view.active_handle = -1;
    view.area_override = nullptr;
    read_map();
    enter(workspace); /* the new picks need its family and mask */
    say("Reloaded");
    return true;
}

void Desk::restore()
{
    std::string what, err;

    const SpriteIds ids = project.ids();
    const auto fits = [&ids](const std::string &file, std::string &why) {
        return names_known_sprites(file, ids, why);
    };

    if (!restore_last_backup(project.content, fits, what, err)) {
        say("Cannot restore: " + err);
    } else if (reload()) {
        say(what);
    }
}

void Desk::answer_item(const ItemPanelResult &r)
{
    ItemUi &items = picks.items;

    if (!r.message.empty()) {
        say(r.message);
    }
    if ((r.centre || items.go_to) && items.selected >= 0) {
        view.centre_on(map.items[(size_t)items.selected].x, map.items[(size_t)items.selected].y);
    }
    items.go_to = false;
}

void Desk::answer_npc(const ItemPanelResult &r)
{
    const int selected = picks.npcs.selected;

    if (!r.message.empty()) {
        say(r.message);
    }
    if (r.centre && selected >= 0 && map.npcs[(size_t)selected].on_map()) {
        view.centre_on(map.npcs[(size_t)selected].x, map.npcs[(size_t)selected].y);
    }
}

void Desk::show_area(int index)
{
    if (index >= 0 && index < (int)map.areas.size()) {
        const Area &a = map.areas[(size_t)index];

        view.centre_on((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
    }
}
